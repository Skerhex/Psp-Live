#ifndef DSFL_NET_H
#define DSFL_NET_H

enum { NET_OFF = 0, NET_JOINING, NET_READY, NET_FAILED };

void net_begin(void);
int net_state(void);
void net_poll(void);
const char *net_addr(void);
const char *net_detail(void);
void net_end(void);
void net_vblank(void);

#endif
