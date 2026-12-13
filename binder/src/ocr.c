#include "app.h"
#include "ocr.h"
#include <math.h>

#define GLYPH_W 20
#define GLYPH_H 28
#define MAX_TEMPLATES 1400

typedef struct {
    unsigned char digit;
    unsigned char pixels[GLYPH_W * GLYPH_H];
    unsigned char dilated[GLYPH_W * GLYPH_H];
    int dilated_sum;
    int source_w;
    int source_h;
} GlyphTemplate;

static GlyphTemplate *g_templates;
static int g_templateCount;
static int g_templatesReady;

static wchar_t lower_char(wchar_t c) {
    if (c >= L'A' && c <= L'Z') return c + 32;
    if (c >= 0x0410 && c <= 0x042F) return c + 32;
    if (c == 0x0401) return 0x0451;
    return (wchar_t)towlower(c);
}

static int confusable_digit(wchar_t c) {
    switch (c) {
        case L'O': case L'o': case 0x041E: case 0x043E: return 0;
        case L'I': case L'l': case L'|': return 1;
        case L'Z': case L'z': return 2;
        case L'A': return 4;
        case L'S': case L's': case 0x0405: return 5;
        case L'b': case 0x042C: return 6;
        case L'B': return 8;
        case L'g': case L'q': return 9;
        default: break;
    }
    return -1;
}

static int contains_wide_ci(const wchar_t *text, const wchar_t *needle) {
    size_t n = wcslen(needle);
    size_t len = wcslen(text);
    size_t i, j;
    if (!n) return 1;
    for (i = 0; i + n <= len; i++) {
        for (j = 0; j < n; j++) {
            if (lower_char(text[i + j]) != lower_char(needle[j])) break;
        }
        if (j == n) return 1;
    }
    return 0;
}

int ocr_extract_static_id(const wchar_t *text, const char *hint, char *out, int out_cap, int *confidence, wchar_t *normalized, int normalized_cap) {
    wchar_t *hint_w = hint && *hint ? utf8_to_wide(hint) : NULL;
    int len = text ? (int)wcslen(text) : 0;
    int i = 0;
    int best_score = -1;
    wchar_t best[64];
    int best_len = 0;
    int best_conf = 0;

    if (out_cap > 0) out[0] = 0;
    if (confidence) *confidence = 0;
    if (normalized && normalized_cap > 0) {
        int n = len < normalized_cap - 1 ? len : normalized_cap - 1;
        for (i = 0; i < n; i++) {
            wchar_t c = text[i];
            if (c == L'\r') c = L' ';
            if (c == L'\n' || c == L'\t') c = L' ';
            normalized[i] = c;
        }
        normalized[n] = 0;
    }
    best[0] = 0;
    if (!text || !len) {
        free(hint_w);
        return 0;
    }

    i = 0;
    while (i < len) {
        wchar_t raw[64];
        wchar_t digits[64];
        int raw_len = 0;
        int digit_count = 0;
        int start = i;
        int end;
        int score;
        int context_start;
        int context_end;
        int j;
        int line_no = 0;
        int line_bonus;
        int line_start, line_end;
        wchar_t line_text[160];
        int line_len;
        int service_number = 0;
        wchar_t before = 0, after = 0;
        int adjacent_letters = 0;

        while (i < len && raw_len < 60) {
            wchar_t c = text[i];
            int d = -1;
            if (c >= L'0' && c <= L'9') d = c - L'0';
            else if (digit_count > 0 || (i + 1 < len && ((text[i + 1] >= L'0' && text[i + 1] <= L'9')))) {
                d = confusable_digit(c);
            }
            if (d < 0) break;
            raw[raw_len++] = c;
            digits[digit_count++] = (wchar_t)(L'0' + d);
            i++;
        }
        if (!digit_count) {
            i++;
            continue;
        }
        end = i;
        if (start > 0) before = text[start - 1];
        if (end < len) after = text[end];
        if ((before >= L'A' && before <= L'Z') || (before >= L'a' && before <= L'z') || before == L'_') adjacent_letters = 1;
        if ((after >= L'A' && after <= L'Z') || (after >= L'a' && after <= L'z') || after == L'_') adjacent_letters = 1;

        context_start = start - 36;
        if (context_start < 0) context_start = 0;
        context_end = end + 12;
        if (context_end > len) context_end = len;
        for (j = 0; j < start; j++) if (text[j] == L'\n') line_no++;
        line_bonus = 10 - line_no * 3;
        if (line_bonus < -8) line_bonus = -8;
        line_start = start;
        while (line_start > 0 && text[line_start - 1] != L'\n' && text[line_start - 1] != L'\r') line_start--;
        line_end = end;
        while (line_end < len && text[line_end] != L'\n' && text[line_end] != L'\r') line_end++;
        line_len = line_end - line_start;
        if (line_len > 159) line_len = 159;
        if (line_len > 0) wmemcpy(line_text, text + line_start, (size_t)line_len);
        line_text[line_len > 0 ? line_len : 0] = 0;
        if (contains_wide_ci(line_text, L"hp") || contains_wide_ci(line_text, L"arm")
            || contains_wide_ci(line_text, L"frac") || contains_wide_ci(line_text, L"fam")
            || contains_wide_ci(line_text, L"vc:") || contains_wide_ci(line_text, L"xp")
            || contains_wide_ci(line_text, L"уров")) {
            service_number = 1;
        }
        {
            wchar_t context[128];
            int cn = context_end - context_start;
            if (cn > 120) cn = 120;
            wmemcpy(context, text + context_start, (size_t)cn);
            context[cn] = 0;
            score = 46 + digit_count * 4 + line_bonus;
            if (digit_count > 8) score -= (digit_count - 8) * 8;
            if (digit_count <= 2) score -= 42;
            if (service_number) score -= 62;
            if (before == L'#') score += 16;
            if (adjacent_letters) score -= 24;
            if (contains_wide_ci(context, L"static") || contains_wide_ci(context, L"статик")
                || contains_wide_ci(context, L"стат") || contains_wide_ci(context, L" id")
                || contains_wide_ci(context, L"ид")) {
                score += 34;
            }
            if (hint_w && contains_wide_ci(context, hint_w)) score += 40;
            if (digit_count >= 2 && digit_count <= 7) score += 8;
            for (j = 0; j < digit_count; j++) {
                if (raw[j] < L'0' || raw[j] > L'9') score -= 3;
            }
            if (score > best_score) {
                best_score = score;
                memcpy(best, digits, (size_t)digit_count * sizeof(wchar_t));
                best[digit_count] = 0;
                best_len = digit_count;
            }
        }
    }
    free(hint_w);
    if (best_len < 3 || best_score < 50) return 0;
    best_conf = best_score;
    if (best_conf > 98) best_conf = 98;
    if (best_conf < 35) best_conf = 35;
    {
        char *u = wide_to_utf8(best);
        strncpy(out, u, (size_t)out_cap - 1);
        out[out_cap - 1] = 0;
        free(u);
    }
    if (confidence) *confidence = best_conf;
    return 1;
}

static int otsu_threshold(const unsigned char *gray, int count) {
    int hist[256] = {0};
    int i;
    double sum = 0, sum_b = 0;
    int w_b = 0;
    double max_var = -1;
    int threshold = 128;
    for (i = 0; i < count; i++) hist[gray[i]]++;
    for (i = 0; i < 256; i++) sum += (double)i * hist[i];
    for (i = 0; i < 256; i++) {
        double w_f;
        double m_b, m_f, var;
        w_b += hist[i];
        if (!w_b) continue;
        w_f = count - w_b;
        if (w_f <= 0) break;
        sum_b += (double)i * hist[i];
        m_b = sum_b / w_b;
        m_f = (sum - sum_b) / w_f;
        var = (double)w_b * w_f * (m_b - m_f) * (m_b - m_f);
        if (var > max_var) {
            max_var = var;
            threshold = i;
        }
    }
    return threshold;
}

static void normalize_mask(const unsigned char *mask, int w, int h, int bx, int by, int bw, int bh, unsigned char *out) {
    int x, y;
    double scale;
    int dw, dh, ox, oy;
    memset(out, 0, GLYPH_W * GLYPH_H);
    if (bw <= 0 || bh <= 0) return;
    scale = (double)(GLYPH_W - 2) / bw;
    if ((double)(GLYPH_H - 2) / bh < scale) scale = (double)(GLYPH_H - 2) / bh;
    dw = (int)(bw * scale + 0.5);
    dh = (int)(bh * scale + 0.5);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > GLYPH_W) dw = GLYPH_W;
    if (dh > GLYPH_H) dh = GLYPH_H;
    ox = (GLYPH_W - dw) / 2;
    oy = (GLYPH_H - dh) / 2;
    for (y = 0; y < dh; y++) {
        int sy = by + y * bh / dh;
        for (x = 0; x < dw; x++) {
            int sx = bx + x * bw / dw;
            if (sx >= 0 && sx < w && sy >= 0 && sy < h && mask[sy * w + sx]) {
                out[(oy + y) * GLYPH_W + ox + x] = 1;
            }
        }
    }
}

static void dilate_glyph(const unsigned char *src, unsigned char *dst) {
    int x, y;
    for (y = 0; y < GLYPH_H; y++) {
        for (x = 0; x < GLYPH_W; x++) {
            int on = src[y * GLYPH_W + x];
            if (!on && x > 0) on |= src[y * GLYPH_W + x - 1];
            if (!on && x + 1 < GLYPH_W) on |= src[y * GLYPH_W + x + 1];
            if (!on && y > 0) on |= src[(y - 1) * GLYPH_W + x];
            if (!on && y + 1 < GLYPH_H) on |= src[(y + 1) * GLYPH_W + x];
            dst[y * GLYPH_W + x] = (unsigned char)on;
        }
    }
}

static double glyph_similarity_template(const unsigned char *a, const GlyphTemplate *t) {
    unsigned char da[GLYPH_W * GLYPH_H];
    int best_inter = -1;
    int sum_a = 0;
    int dx, dy, x, y;
    dilate_glyph(a, da);
    for (y = 0; y < GLYPH_H; y++) {
        for (x = 0; x < GLYPH_W; x++) sum_a += da[y * GLYPH_W + x];
    }
    if (!sum_a || !t->dilated_sum) return 0;
    for (dy = -1; dy <= 1; dy++) {
        for (dx = -1; dx <= 1; dx++) {
            int inter = 0;
            for (y = 0; y < GLYPH_H; y++) {
                int sy = y + dy;
                if (sy < 0 || sy >= GLYPH_H) continue;
                for (x = 0; x < GLYPH_W; x++) {
                    int sx = x + dx;
                    if (sx < 0 || sx >= GLYPH_W) continue;
                    if (da[y * GLYPH_W + x] && t->dilated[sy * GLYPH_W + sx]) inter++;
                }
            }
            if (inter > best_inter) best_inter = inter;
        }
    }
    return 2.0 * best_inter / (double)(sum_a + t->dilated_sum);
}

static void add_glyph_template(int digit, const unsigned char *mask, int w, int h, int bx, int by, int bw, int bh) {
    GlyphTemplate *t;
    int i;
    if (g_templateCount >= MAX_TEMPLATES || bw <= 0 || bh <= 0) return;
    t = &g_templates[g_templateCount++];
    t->digit = (unsigned char)digit;
    t->source_w = bw;
    t->source_h = bh;
    normalize_mask(mask, w, h, bx, by, bw, bh, t->pixels);
    dilate_glyph(t->pixels, t->dilated);
    t->dilated_sum = 0;
    for (i = 0; i < GLYPH_W * GLYPH_H; i++) t->dilated_sum += t->dilated[i];
}

static void render_font_templates(const wchar_t *face, int size, int weight, int italic) {
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO bi;
    void *bits = NULL;
    HBITMAP bmp;
    HBITMAP old_bmp;
    HFONT font;
    HFONT old_font;
    int w = 96, h = 96;
    int digit;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bmp) {
        DeleteDC(dc);
        ReleaseDC(NULL, screen);
        return;
    }
    old_bmp = (HBITMAP)SelectObject(dc, bmp);
    font = CreateFontW(-size, 0, 0, 0, weight, italic ? TRUE : FALSE, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    old_font = (HFONT)SelectObject(dc, font);
    for (digit = 0; digit <= 9; digit++) {
        unsigned char mask[96 * 96];
        unsigned char *pixels = (unsigned char *)bits;
        int x, y, bx = w, by = h, bxr = -1, byr = -1;
        wchar_t text[2];
        RECT rc = {0, 0, w, h};
        HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(dc, &rc, white);
        DeleteObject(white);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(0, 0, 0));
        text[0] = (wchar_t)(L'0' + digit);
        text[1] = 0;
        DrawTextW(dc, text, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        GdiFlush();
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                unsigned char *p = pixels + (y * w + x) * 4;
                int gray = (p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8;
                int on = gray < 180;
                mask[y * w + x] = (unsigned char)on;
                if (on) {
                    if (x < bx) bx = x;
                    if (x > bxr) bxr = x;
                    if (y < by) by = y;
                    if (y > byr) byr = y;
                }
            }
        }
        if (bxr >= bx && byr >= by) {
            add_glyph_template(digit, mask, w, h, bx, by, bxr - bx + 1, byr - by + 1);
        }
    }
    SelectObject(dc, old_font);
    SelectObject(dc, old_bmp);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

static void ensure_templates(void) {
    static const wchar_t *faces[] = {
        L"Arial", L"Calibri", L"Segoe UI", L"Tahoma", L"Verdana", L"Consolas",
        L"Courier New", L"Lucida Console", L"Trebuchet MS", L"Times New Roman",
        L"Georgia", L"Impact"
    };
    static const int sizes[] = {28, 44};
    int i, s, w;
    if (g_templatesReady) return;
    g_templatesReady = 1;
    g_templates = (GlyphTemplate *)xmalloc(sizeof(GlyphTemplate) * MAX_TEMPLATES);
    g_templateCount = 0;
    for (i = 0; i < (int)(sizeof(faces) / sizeof(faces[0])); i++) {
        for (s = 0; s < (int)(sizeof(sizes) / sizeof(sizes[0])); s++) {
            for (w = 0; w < 2; w++) {
                render_font_templates(faces[i], sizes[s], w ? 700 : 400, 0);
            }
        }
    }
}

typedef struct {
    int x, y, w, h;
    int used;
} Component;

static int components_from_mask(const unsigned char *mask, int w, int h, Component **out) {
    unsigned char *seen = (unsigned char *)xmalloc((size_t)w * h);
    int *queue = (int *)xmalloc(sizeof(int) * (size_t)w * h);
    Component *comps = NULL;
    int count = 0;
    int x, y;
    memset(seen, 0, (size_t)w * h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            int head = 0, tail = 0;
            int minx = x, maxx = x, miny = y, maxy = y;
            int area = 0;
            int idx = y * w + x;
            if (!mask[idx] || seen[idx]) continue;
            queue[tail++] = idx;
            seen[idx] = 1;
            while (head < tail) {
                int p = queue[head++];
                int px = p % w, py = p / w;
                int dy, dx;
                area++;
                if (px < minx) minx = px;
                if (px > maxx) maxx = px;
                if (py < miny) miny = py;
                if (py > maxy) maxy = py;
                for (dy = -1; dy <= 1; dy++) {
                    for (dx = -1; dx <= 1; dx++) {
                        int nx = px + dx, ny = py + dy;
                        int ni;
                        if (!dx && !dy) continue;
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                        ni = ny * w + nx;
                        if (mask[ni] && !seen[ni]) {
                            seen[ni] = 1;
                            queue[tail++] = ni;
                        }
                    }
                }
            }
            {
                int cw = maxx - minx + 1;
                int ch = maxy - miny + 1;
                if (area >= 5 && cw >= 2 && ch >= 7 && cw <= 80 && ch <= h && cw <= ch * 2) {
                    comps = (Component *)xrealloc(comps, sizeof(Component) * (count + 1));
                    comps[count].x = minx;
                    comps[count].y = miny;
                    comps[count].w = cw;
                    comps[count].h = ch;
                    comps[count].used = 0;
                    count++;
                }
            }
        }
    }
    free(seen);
    free(queue);
    *out = comps;
    return count;
}

static int component_sort_x(const void *a, const void *b) {
    const Component *ca = (const Component *)a;
    const Component *cb = (const Component *)b;
    return ca->x - cb->x;
}

static int classify_component(const unsigned char *mask, int w, int h, const Component *c, int *second_gap) {
    unsigned char glyph[GLYPH_W * GLYPH_H];
    double class_best[10];
    double best = -1, second = -1;
    int best_digit = 0;
    int d, i;
    double aspect = (double)c->w / c->h;
    normalize_mask(mask, w, h, c->x, c->y, c->w, c->h, glyph);
    for (d = 0; d < 10; d++) class_best[d] = -1;
    for (i = 0; i < g_templateCount; i++) {
        double sim = glyph_similarity_template(glyph, &g_templates[i]);
        double ta = (double)g_templates[i].source_w / g_templates[i].source_h;
        double penalty = fabs(log(aspect / ta)) * 0.055;
        sim -= penalty;
        if (sim > class_best[g_templates[i].digit]) class_best[g_templates[i].digit] = sim;
    }
    for (d = 0; d < 10; d++) {
        if (class_best[d] > best) {
            second = best;
            best = class_best[d];
            best_digit = d;
        } else if (class_best[d] > second) {
            second = class_best[d];
        }
    }
    if (second_gap) *second_gap = (int)((best - second) * 100);
    if (best < 0) return 0;
    return best_digit * 100 + (int)(best * 99);
}

static int try_mask_candidate(const unsigned char *mask, int w, int h, char *out, int out_cap, int *confidence) {
    Component *comps = NULL;
    int count = components_from_mask(mask, w, h, &comps);
    int best_score = -1;
    char best_text[64] = "";
    int best_conf = 0;
    int i, j;
    if (count <= 0) {
        free(comps);
        return 0;
    }
    qsort(comps, (size_t)count, sizeof(Component), component_sort_x);
    for (i = 0; i < count; i++) {
        int digit_code = classify_component(mask, w, h, &comps[i], NULL);
        comps[i].used = digit_code;
    }
    for (i = 0; i < count; i++) {
        char text[64];
        int tlen = 0;
        int score_sum = 0;
        int gap_sum = 0;
        int digits = 0;
        int min_y = comps[i].y;
        int max_y = comps[i].y + comps[i].h;
        for (j = i; j < count; j++) {
            int code = comps[j].used;
            int d = code / 100;
            int sim = code % 100;
            int gap;
            if (j > i) {
                int prev = j - 1;
                int overlap = (comps[prev].y + comps[prev].h < comps[j].y + comps[j].h
                    ? comps[prev].y + comps[prev].h : comps[j].y + comps[j].h)
                    - (comps[prev].y > comps[j].y ? comps[prev].y : comps[j].y);
                int min_h = comps[prev].h < comps[j].h ? comps[prev].h : comps[j].h;
                int max_h = comps[prev].h > comps[j].h ? comps[prev].h : comps[j].h;
                gap = comps[j].x - (comps[prev].x + comps[prev].w);
                if (overlap < min_h * 55 / 100 || max_h > min_h * 18 / 10 || gap > max_h * 3 || gap < -4) break;
            }
            if (sim < 58) {
                if (digits) break;
                continue;
            }
            if (tlen >= 60) break;
            text[tlen++] = (char)('0' + d);
            text[tlen] = 0;
            score_sum += sim;
            gap_sum += comps[j].h;
            digits++;
            if (comps[j].y < min_y) min_y = comps[j].y;
            if (comps[j].y + comps[j].h > max_y) max_y = comps[j].y + comps[j].h;
        }
        if (digits >= 3) {
            int avg = score_sum / digits;
            int avg_h = gap_sum / digits;
            int center_penalty = abs((comps[i].x + comps[i].w / 2) - w / 2) * 8 / (w > 0 ? w : 1);
            int score = avg + digits * 3 - center_penalty;
            if (digits >= 2) score += 6;
            if (avg_h < 8) score -= 10;
            if (score > best_score) {
                best_score = score;
                strncpy(best_text, text, sizeof(best_text) - 1);
                best_text[sizeof(best_text) - 1] = 0;
                best_conf = avg - (digits == 1 ? 8 : 0);
            }
        }
    }
    free(comps);
    if (strlen(best_text) < 3 || best_conf < 56) return 0;
    strncpy(out, best_text, (size_t)out_cap - 1);
    out[out_cap - 1] = 0;
    if (best_conf > 96) best_conf = 96;
    *confidence = best_conf;
    return 1;
}

int ocr_digit_fallback(const OcrImage *image, const char *hint, char *out, int out_cap, int *confidence) {
    unsigned char *mask;
    int w = image->width, h = image->height;
    int threshold;
    int i;
    int ok = 0;
    (void)hint;
    if (!image->gray || w <= 0 || h <= 0) return 0;
    ensure_templates();
    threshold = otsu_threshold(image->gray, w * h);
    mask = (unsigned char *)xmalloc((size_t)w * h);
    for (i = 0; i < w * h; i++) mask[i] = image->gray[i] > threshold;
    ok = try_mask_candidate(mask, w, h, out, out_cap, confidence);
    if (!ok) {
        for (i = 0; i < w * h; i++) mask[i] = image->gray[i] < threshold;
        ok = try_mask_candidate(mask, w, h, out, out_cap, confidence);
    }
    free(mask);
    return ok;
}

void ocr_image_free(OcrImage *image) {
    if (!image) return;
    free(image->bgra);
    free(image->gray);
    memset(image, 0, sizeof(*image));
}
