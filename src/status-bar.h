#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void status_bar_attach(void *main_window, const char *ram_text, const char *gpu_text);
void status_bar_detach(void);

#ifdef __cplusplus
}
#endif
