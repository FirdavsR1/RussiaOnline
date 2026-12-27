#include "stats_shim.h"
#include "stats.h"
#include <assert.h>

static int run_checks(void);

int main(void) {
    system("rm -rf /tmp/binder-stats-rules");
    assert(run_checks() == 0);
    system("rm -rf /tmp/binder-stats-rules");
    return 0;
}

static int run_checks(void) {
    StatsDay day;
    StatsSummary sum;
    StatsDay recent[4];
    int reports, vacations;

    assert(stats_days_in_month(2024, 2) == 29);
    assert(stats_days_in_month(2026, 2) == 28);
    assert(stats_day_of_week(2026, 12, 27) == 6); /* Sunday */
    assert(stats_day_of_week(2026, 12, 21) == 0); /* Monday */

    /* Report norms follow the date: Monday-Friday and Saturday-Sunday. */
    assert(stats_report_norm(2026, 12, 21, 90, 120) == 90);
    assert(stats_report_norm(2026, 12, 25, 90, 120) == 90);
    assert(stats_report_norm(2026, 12, 26, 90, 120) == 120);
    assert(stats_report_norm(2026, 12, 27, 90, 120) == 120);
    assert(stats_report_norm(2026, 12, 21, -5, 120) == 0);
    assert(stats_report_norm(2026, 12, 26, 90, 2000000) == 999999);
    memset(&day, 0, sizeof(day));
    day.auto_reports = 89;
    assert(!stats_norm_met(&day, 90));
    day.auto_reports = 90;
    assert(stats_norm_met(&day, 90));
    day.auto_reports = 119;
    assert(!stats_norm_met(&day, 120));
    day.auto_reports = 120;
    assert(stats_norm_met(&day, 120));
    assert(!stats_norm_met(&day, 0));
    day.vacation = 1;
    assert(stats_norm_met(&day, 120));

    stats_init();
    assert(!stats_get_day(2026, 12, 27, &day));
    assert(stats_record_report_click());
    assert(stats_record_report_click());
    assert(stats_record_report_click());
    assert(stats_get_day(2026, 12, 27, &day));
    assert(day.auto_reports == 3 && stats_day_reports(&day) == 3);

    /* Reconciliation sets the visible value now; later clicks keep adding. */
    assert(stats_set_manual(2026, 12, 27, 7, 0));
    assert(stats_get_day(2026, 12, 27, &day));
    assert(day.manual_set && day.manual_base == 3 && stats_day_reports(&day) == 7);
    assert(stats_record_report_click());
    assert(stats_get_day(2026, 12, 27, &day));
    assert(day.auto_reports == 4 && stats_day_reports(&day) == 8);

    stats_summary(&sum);
    assert(sum.today_reports == 8);
    assert(sum.today_clicks == 4);
    assert(sum.month_reports == 8);

    assert(stats_set_vacation(2026, 12, 27, 1));
    stats_summary(&sum);
    assert(sum.today_reports == 8);
    assert(sum.month_reports == 8);
    assert(sum.total_reports == 8);
    assert(sum.month_vacation_days == 1);
    assert(stats_get_day(2026, 12, 27, &day));
    assert(stats_day_counted_reports(&day) == 8);
    /* Нажатия в отпуске продолжают прибавляться к статистике. */
    assert(stats_record_report_click());
    stats_summary(&sum);
    assert(sum.today_reports == 9 && sum.today_clicks == 5);
    assert(stats_get_day(2026, 12, 27, &day));
    assert(day.auto_reports == 5 && stats_day_counted_reports(&day) == 9);
    assert(stats_set_vacation(2026, 12, 27, 0));

    /* Past days can be filled in manually; totals include both days. */
    assert(stats_set_manual(2026, 12, 26, 15, 0));
    stats_month_totals(2026, 12, &reports, &vacations);
    assert(reports == 24 && vacations == 0);

    assert(stats_clear_manual(2026, 12, 27));
    assert(stats_get_day(2026, 12, 27, &day));
    assert(!day.manual_set && stats_day_reports(&day) == 5);
    stats_month_totals(2026, 12, &reports, &vacations);
    assert(reports == 20 && vacations == 0);

    assert(stats_recent_days(recent, 4) == 2);
    assert(strcmp(recent[0].date, "2026-12-27") == 0);
    assert(strcmp(recent[1].date, "2026-12-26") == 0);

    stats_shutdown();
    stats_init();
    assert(stats_get_day(2026, 12, 26, &day));
    assert(day.manual_set && stats_day_reports(&day) == 15);
    assert(stats_get_day(2026, 12, 27, &day));
    assert(!day.manual_set && day.auto_reports == 5);
    stats_shutdown();
    return 0;
}
