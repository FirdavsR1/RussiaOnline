#ifndef OCR_H
#define OCR_H

int winrt_ocr_is_available(void);
int winrt_ocr_engine_available(void);
int winrt_ocr_recognize_bgra(const unsigned char *bgra, int width, int height, wchar_t *out, int out_cap);

typedef struct {
    unsigned char *bgra;
    unsigned char *gray;
    int width;
    int height;
} OcrImage;

void ocr_image_free(OcrImage *image);
int ocr_capture_screen(const RECT *rc, OcrImage *image);
int ocr_extract_static_id(const wchar_t *text, const char *hint, char *out, int out_cap, int *confidence, wchar_t *normalized, int normalized_cap);
int ocr_digit_fallback(const OcrImage *image, const char *hint, char *out, int out_cap, int *confidence);

#endif
