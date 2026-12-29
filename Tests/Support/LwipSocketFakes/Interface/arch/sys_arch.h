/* Host-side test shim for lwIP's arch/sys_arch.h. With NO_SYS=0 lwip/sys.h
 * asks the port for these types the moment a test includes lwip/tcpip.h. None
 * is a real primitive: the fakes supply whichever functions an adapter
 * reaches. */
#ifndef LWIP_ARCH_SYS_ARCH_H
#define LWIP_ARCH_SYS_ARCH_H

typedef int sys_mutex_t;
typedef int sys_sem_t;
typedef int sys_mbox_t;
typedef int sys_thread_t;

#endif /* LWIP_ARCH_SYS_ARCH_H */
