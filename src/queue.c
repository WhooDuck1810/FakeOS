#include <stdio.h>
#include <stdlib.h>
#include "queue.h"

int empty(struct queue_t *q)
{
        if (q == NULL)
                return 1;
        return (q->size == 0);
}

void enqueue(struct queue_t *q, struct pcb_t *proc)
{
        /* Put a new process to queue [q].
         * Protected by the queue's internal mutex to prevent races
         * when multiple CPUs/threads enqueue simultaneously.
         */
        if (q == NULL || proc == NULL)
                return;
        if (q->size >= MAX_QUEUE_SIZE)
                return; /* Queue is full */

        pthread_mutex_lock(&q->lock);
        q->proc[q->size] = proc;
        q->size++;
        pthread_mutex_unlock(&q->lock);
}

struct pcb_t *dequeue(struct queue_t *q)
{
        /* Return the PCB with the highest priority (lowest priority value)
         * and remove it from the queue.
         * Protected by the queue's internal mutex.
         */
        if (q == NULL || q->size == 0)
                return NULL;

        pthread_mutex_lock(&q->lock);

        if (q->size == 0) {
                pthread_mutex_unlock(&q->lock);
                return NULL;
        }

        /* Find the index of the process with the highest priority (smallest value) */
        int best_idx = 0;
        int i;
        for (i = 1; i < q->size; i++) {
                if (q->proc[i]->priority < q->proc[best_idx]->priority)
                        best_idx = i;
        }

        struct pcb_t *proc = q->proc[best_idx];

        /* Shift remaining entries left to close the gap */
        for (i = best_idx; i < q->size - 1; i++)
                q->proc[i] = q->proc[i + 1];

        q->size--;
        pthread_mutex_unlock(&q->lock);

        return proc;
}

struct pcb_t *purgequeue(struct queue_t *q, struct pcb_t *proc)
{
        /* Remove a specific process from the queue by pointer identity.
         * Returns the removed PCB, or NULL if not found.
         */
        if (q == NULL || proc == NULL || q->size == 0)
                return NULL;

        pthread_mutex_lock(&q->lock);

        int found = -1;
        int i;
        for (i = 0; i < q->size; i++) {
                if (q->proc[i] == proc) {
                        found = i;
                        break;
                }
        }

        if (found == -1) {
                pthread_mutex_unlock(&q->lock);
                return NULL;
        }

        struct pcb_t *removed = q->proc[found];

        /* Shift remaining entries left */
        for (i = found; i < q->size - 1; i++)
                q->proc[i] = q->proc[i + 1];

        q->size--;
        pthread_mutex_unlock(&q->lock);

        return removed;
}
