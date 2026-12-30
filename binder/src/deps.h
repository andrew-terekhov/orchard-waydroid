/* SPDX-License-Identifier: GPL-2.0 */
#ifndef BINDER_DEPS_H
#define BINDER_DEPS_H
struct ipc_namespace;
extern struct ipc_namespace *binder_init_ipc_ns;
int binder_resolve_deps(void);
#endif
