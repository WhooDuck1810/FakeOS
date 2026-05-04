
#ifndef QUEUE_H
#define QUEUE_H

#include "common.h"
#include <pthread.h>

#define MAX_QUEUE_SIZE 50

struct queue_t {
	struct pcb_t * proc[MAX_QUEUE_SIZE];
	int size;
	pthread_mutex_t lock; /* Mutex to protect concurrent enqueue/dequeue */
};

void enqueue(struct queue_t * q, struct pcb_t * proc);

struct pcb_t * dequeue(struct queue_t * q);

struct pcb_t *purgequeue(struct queue_t *q, struct pcb_t *proc);

int empty(struct queue_t * q);

#endif

