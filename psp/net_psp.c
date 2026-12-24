/* The Wi-Fi page is not ported yet: report it as unavailable. Files go over USB. */
#include "net.h"
#include "web.h"

static int s_state = NET_OFF;
void net_begin(void) { s_state = NET_FAILED; }
int net_state(void) { return s_state; }
void net_poll(void) {}
const char *net_addr(void) { return ""; }
const char *net_detail(void) { return "not on PSP yet: use USB"; }
void net_end(void) { s_state = NET_OFF; }
void net_vblank(void)
{
    extern void swiWaitForVBlank(void);
    swiWaitForVBlank();
}

int web_start(int port, const char *root, const WebHooks *h, char *err, int errLen)
{
    (void)port;
    (void)root;
    (void)h;
    if (errLen > 0) err[0] = 0;
    return 0;
}
void web_stop(void) {}
void web_poll(const Project *p) { (void)p; }
int web_running(void) { return 0; }
const char *web_activity(void) { return ""; }
int web_sending(void) { return -1; }
int web_receiving(void) { return -1; }
