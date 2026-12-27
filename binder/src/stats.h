#ifndef STATS_H
#define STATS_H

typedef struct {
    char date[11];          /* YYYY-MM-DD, local game date */
    int auto_reports;       /* actual presses of the tracked answer button */
    int manual_set;         /* user reconciled the value with the admin panel */
    int manual_reports;     /* corrected value at the moment of reconciliation */
    int manual_base;        /* automatic counter at that moment */
    int vacation;           /* vacation day: shown in calendar, excluded from totals */
} StatsDay;

typedef struct {
    int today_reports;
    int today_clicks;
    int month_reports;
    int month_vacation_days;
    int total_reports;
    int total_clicks;
    int total_vacation_days;
} StatsSummary;

void stats_init(void);
void stats_shutdown(void);
int stats_save(void);
int stats_record_report_click(void);

void stats_today(int *year, int *month, int *day);
int stats_days_in_month(int year, int month);
int stats_day_of_week(int year, int month, int day); /* Monday = 0 */
int stats_valid_date(int year, int month, int day);

int stats_get_day(int year, int month, int day, StatsDay *out);
int stats_day_reports(const StatsDay *day);
int stats_report_norm(int year, int month, int day, int weekday_norm, int weekend_norm);
int stats_norm_met(const StatsDay *day, int norm);
int stats_day_counted_reports(const StatsDay *day);
int stats_set_manual(int year, int month, int day, int reports, int vacation);
int stats_clear_manual(int year, int month, int day);
int stats_set_vacation(int year, int month, int day, int vacation);

void stats_summary(StatsSummary *out);
void stats_month_totals(int year, int month, int *reports, int *vacation_days);
int stats_recent_days(StatsDay *out, int max_count);

#endif
