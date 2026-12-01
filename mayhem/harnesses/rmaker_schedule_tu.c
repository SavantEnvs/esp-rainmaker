/* The upstream schedule service, compiled as-is (it is #included unchanged, so SanCov and the debug
 * info still attribute every line to components/esp_rainmaker/src/core/esp_rmaker_schedule.c), plus a
 * fixture-only reset that frees every schedule directly from the service's own list.
 *
 * Removing entries through set-params "remove" messages depends on reading back the service's reported
 * list, and that report is not always parseable (an entry without an action is reported as
 * "action":, ) nor do decoded/truncated ids always round-trip, so state could leak between inputs. */
#include "esp_rmaker_schedule.c"

void rmaker_fixture_schedule_clear(void)
{
    if (!schedule_priv_data) abort();
    esp_rmaker_schedule_t *s;
    while ((s = schedule_priv_data->schedule_list) != NULL) {
        schedule_priv_data->schedule_list = s->next;
        schedule_priv_data->total_schedules--;
        esp_rmaker_schedule_remove(s);
        esp_rmaker_schedule_free(s);
    }
    if (schedule_priv_data->total_schedules != 0) abort();
    schedule_priv_data->index = 0;
    /* The first "enable" starts the time-sync wait (time is never synced on the host); undo it so every
     * input starts from the state right after esp_rmaker_schedule_enable(). */
    if (schedule_priv_data->time_sync_timer) {
        esp_rmaker_schedule_timesync_timer_deinit();
    }
    schedule_priv_data->time_sync_state = TIME_SYNC_NOT_STARTED;
    esp_rmaker_schedule_report_params();
}
