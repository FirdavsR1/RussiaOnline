#ifndef REPORT_OVERLAY_H
#define REPORT_OVERLAY_H

void report_overlay_init(void);
void report_overlay_shutdown(void);
void report_overlay_sync(int enabled);
void report_overlay_hide(void);
int report_overlay_is_button_point(int x, int y);

#endif
