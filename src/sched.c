/*
 * Copyright (C) 2026 pdnguyen of HCMC University of Technology VNU-HCM
 */

/* LamiaAtrium release
 * Source Code License Grant: The authors hereby grant to Licensee
 * personal permission to use and modify the Licensed Source Code
 * for the sole purpose of studying while attending the course CO2018.
 */

#include "queue.h"
#include "sched.h"
#include <pthread.h>

#include <stdlib.h>
#include <stdio.h>

static struct queue_t ready_queue;
static struct queue_t run_queue;
static pthread_mutex_t queue_lock;

static struct queue_t running_list;

#ifdef MLQ_SCHED
static struct queue_t mlq_ready_queue[MAX_PRIO];
static int slot[MAX_PRIO];
#endif

int queue_empty(void) {
#ifdef MLQ_SCHED
	unsigned long prio;
	for (prio = 0; prio < MAX_PRIO; prio++)
		if(!empty(&mlq_ready_queue[prio])) 
			return -1;
#endif
	return (empty(&ready_queue) && empty(&run_queue));
}

void init_scheduler(void) {
#ifdef MLQ_SCHED
        int i;
	for (i = 0; i < MAX_PRIO; i++) {
		mlq_ready_queue[i].size = 0;
		pthread_mutex_init(&mlq_ready_queue[i].lock, NULL);
		slot[i] = MAX_PRIO - i; /* Higher prio index = more slots */
	}
#endif
	ready_queue.size = 0;
	run_queue.size = 0;
	running_list.size = 0;

	pthread_mutex_init(&ready_queue.lock, NULL);
	pthread_mutex_init(&run_queue.lock, NULL);
	pthread_mutex_init(&running_list.lock, NULL);
	pthread_mutex_init(&queue_lock, NULL);
}

#ifdef MLQ_SCHED
/*
 * MLQ Stateful scheduler:
 *   prio 0 = highest priority, gets MAX_PRIO slots
 *   prio MAX_PRIO-1 = lowest priority, gets 1 slot
 *
 * We track per-priority remaining slots; when a priority level's slots
 * are exhausted we reset it and move to the next lower priority.
 */

/* Persistent scheduling state */
static int cur_prio    = 0;
static int cur_slot_remaining = 0; /* slots left for cur_prio in this cycle */

struct pcb_t * get_mlq_proc(void) {
	struct pcb_t * proc = NULL;

	pthread_mutex_lock(&queue_lock);

	/* Walk priority levels from high (0) to low (MAX_PRIO-1) */
	int prio;
	for (prio = 0; prio < MAX_PRIO; prio++) {
		if (!empty(&mlq_ready_queue[prio])) {
			/* Honour per-priority slot budget */
			if (prio == cur_prio) {
				if (cur_slot_remaining <= 0)
					cur_slot_remaining = slot[prio];
			} else if (prio < cur_prio || cur_slot_remaining <= 0) {
				/* Higher (or equal after reset) priority found */
				cur_prio = prio;
				cur_slot_remaining = slot[prio];
			}

			proc = dequeue(&mlq_ready_queue[prio]);
			if (proc) {
				cur_slot_remaining--;
				if (cur_slot_remaining <= 0) {
					/* Reset so the next call re-evaluates */
					cur_slot_remaining = 0;
				}
				break;
			}
		}
	}

	if (proc != NULL)
		enqueue(&running_list, proc);

	pthread_mutex_unlock(&queue_lock);
	return proc;
}

void put_mlq_proc(struct pcb_t * proc) {
	proc->krnl->ready_queue        = &ready_queue;
	proc->krnl->mlq_ready_queue    = mlq_ready_queue;
	proc->krnl->running_list       = &running_list;

	/* Remove from running_list, then re-enqueue in its MLQ level */
	pthread_mutex_lock(&queue_lock);
	purgequeue(&running_list, proc);
	enqueue(&mlq_ready_queue[proc->prio], proc);
	pthread_mutex_unlock(&queue_lock);
}

void add_mlq_proc(struct pcb_t * proc) {
	proc->krnl->ready_queue        = &ready_queue;
	proc->krnl->mlq_ready_queue    = mlq_ready_queue;
	proc->krnl->running_list       = &running_list;

	/* Fresh process: just enqueue at its priority level */
	pthread_mutex_lock(&queue_lock);
	enqueue(&mlq_ready_queue[proc->prio], proc);
	pthread_mutex_unlock(&queue_lock);
}

struct pcb_t * get_proc(void) {
	return get_mlq_proc();
}

void put_proc(struct pcb_t * proc) {
	return put_mlq_proc(proc);
}

void add_proc(struct pcb_t * proc) {
	return add_mlq_proc(proc);
}

#else
struct pcb_t * get_proc(void) {
	struct pcb_t * proc = NULL;

	/* Lock to prevent race conditions when the CPU fetches a PCB */
	pthread_mutex_lock(&queue_lock);

	if (!empty(&ready_queue))
		proc = dequeue(&ready_queue);

	if (proc != NULL)
		enqueue(&running_list, proc);

	pthread_mutex_unlock(&queue_lock);

	return proc;
}

void put_proc(struct pcb_t * proc) {
	proc->krnl->ready_queue  = &ready_queue;
	proc->krnl->running_list = &running_list;

	/* Move from running_list back to ready/run queue */
	pthread_mutex_lock(&queue_lock);
	purgequeue(&running_list, proc);
	enqueue(&run_queue, proc);
	pthread_mutex_unlock(&queue_lock);
}

void add_proc(struct pcb_t * proc) {
	proc->krnl->ready_queue  = &ready_queue;
	proc->krnl->running_list = &running_list;

	pthread_mutex_lock(&queue_lock);
	enqueue(&ready_queue, proc);
	pthread_mutex_unlock(&queue_lock);
}
#endif
