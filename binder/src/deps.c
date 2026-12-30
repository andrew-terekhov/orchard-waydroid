// SPDX-License-Identifier: GPL-2.0
/*
 * Kernel functions the binder driver needs but the kernel does not export.
 *
 * The loader passes the address of kallsyms_lookup_name (root reads it from
 * /proc/kallsyms). It is checked before the first call: a wrong address makes
 * the module fail to load instead of crashing the kernel. Every symbol has to
 * resolve before the driver registers anything.
 */
#include <linux/fdtable.h>
#include <linux/ipc_namespace.h>
#include <linux/kallsyms.h>
#include <linux/list_lru.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/sched.h>
#include <linux/security.h>
#include <linux/task_work.h>
#include <linux/wait.h>
#include "deps.h"

static unsigned long kallsyms;
module_param(kallsyms, ulong, 0400);
MODULE_PARM_DESC(kallsyms, "Address of kallsyms_lookup_name");

struct ipc_namespace *binder_init_ipc_ns;

#define DEP(ret, name, proto, args)			\
	static typeof(name) *p_##name;			\
	ret name proto { return p_##name args; }
#define DEP_VOID(name, proto, args)			\
	static typeof(name) *p_##name;			\
	void name proto { p_##name args; }

DEP(int, can_nice, (const struct task_struct *p, const int nice), (p, nice))
DEP(struct file *, file_close_fd, (unsigned int fd), (fd))
DEP(bool, list_lru_del, (struct list_lru *lru, struct list_head *item, int nid,
			 struct mem_cgroup *memcg), (lru, item, nid, memcg))
DEP(struct vm_area_struct *, lock_vma_under_rcu,
    (struct mm_struct *mm, unsigned long address), (mm, address))
DEP_VOID(put_ipc_ns, (struct ipc_namespace *ns), (ns))
DEP(int, security_binder_set_context_mgr, (const struct cred *mgr), (mgr))
DEP(int, security_binder_transaction,
    (const struct cred *from, const struct cred *to), (from, to))
DEP(int, security_binder_transfer_binder,
    (const struct cred *from, const struct cred *to), (from, to))
DEP(int, security_binder_transfer_file,
    (const struct cred *from, const struct cred *to, const struct file *file),
    (from, to, file))
DEP(int, task_work_add, (struct task_struct *task, struct callback_head *twork,
			 enum task_work_notify_mode mode), (task, twork, mode))
DEP_VOID(__wake_up_pollfree, (struct wait_queue_head *wq_head), (wq_head))
DEP_VOID(zap_vma_range, (struct vm_area_struct *vma, unsigned long address,
			 unsigned long size), (vma, address, size))

#define RESOLVE(ptr, name) do {					\
	ptr = (void *)lookup(name);				\
	if (!ptr) {						\
		pr_err("binder_linux: %s not found\n", name);	\
		return -ENOENT;					\
	}							\
} while (0)

int __init binder_resolve_deps(void)
{
	unsigned long (*lookup)(const char *name);
	char sym[KSYM_SYMBOL_LEN];

	sprint_symbol(sym, kallsyms);
	if (!kallsyms || strncmp(sym, "kallsyms_lookup_name+0x0/", 25)) {
		pr_err("binder_linux: kallsyms= is not kallsyms_lookup_name\n");
		return -EINVAL;
	}
	lookup = (void *)kallsyms;

	RESOLVE(binder_init_ipc_ns, "init_ipc_ns");
	RESOLVE(p_can_nice, "can_nice");
	RESOLVE(p_file_close_fd, "file_close_fd");
	RESOLVE(p_list_lru_del, "list_lru_del");
	RESOLVE(p_lock_vma_under_rcu, "lock_vma_under_rcu");
	RESOLVE(p_put_ipc_ns, "put_ipc_ns");
	RESOLVE(p_security_binder_set_context_mgr, "security_binder_set_context_mgr");
	RESOLVE(p_security_binder_transaction, "security_binder_transaction");
	RESOLVE(p_security_binder_transfer_binder, "security_binder_transfer_binder");
	RESOLVE(p_security_binder_transfer_file, "security_binder_transfer_file");
	RESOLVE(p_task_work_add, "task_work_add");
	RESOLVE(p___wake_up_pollfree, "__wake_up_pollfree");
	RESOLVE(p_zap_vma_range, "zap_vma_range");
	return 0;
}

MODULE_DESCRIPTION("Android Binder IPC driver (C implementation, out of tree)");
MODULE_LICENSE("GPL");
