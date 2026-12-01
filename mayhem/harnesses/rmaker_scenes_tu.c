/* The upstream scenes service, compiled as-is (it is #included unchanged, so SanCov and the debug info
 * still attribute every line to components/esp_rainmaker/src/core/esp_rmaker_scenes.c), plus a
 * fixture-only reset that frees every scene directly from the service's own list (see
 * rmaker_schedule_tu.c for why a set-params based removal can leak state). */
#include "esp_rmaker_scenes.c"

void rmaker_fixture_scenes_clear(void)
{
    if (!scenes_priv_data) abort();
    esp_rmaker_scene_t *s;
    while ((s = scenes_priv_data->scenes_list) != NULL) {
        scenes_priv_data->scenes_list = s->next;
        scenes_priv_data->total_scenes--;
        esp_rmaker_scenes_free(s);
    }
    if (scenes_priv_data->total_scenes != 0) abort();
    esp_rmaker_scenes_report_params();
}
