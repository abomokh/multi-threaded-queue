#include <threads.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>

// Node strcture for the queue
typedef struct QNode {
    void* value;
    struct QNode* next_node;
} QNode;

// Queue structure for managing a thread safe queue
typedef struct {
    QNode* head;
    QNode* tail;
    size_t items_processed;                                 // Counter for the no. of items proccesed
    atomic_size_t approximate_processed;                    // Atomice counter for aproximate number of items procesed
    cnd_t nonempty_cv;                                      // condition variable to signal nonempty queue
    mtx_t mutex;                                            // Mutex (lock)
} Queue;

// static queue instance
static Queue queue;

// initializes the queue
void initQueue(void) {
    queue.head = queue.tail = NULL;
    mtx_init(&queue.mutex, mtx_plain);                     // Intialize the mutx (lock)
    cnd_init(&queue.nonempty_cv);                           // Initialize the cond variable
    queue.items_processed = 0;                              	// Initialize items procesed counter
    atomic_store(&queue.approximate_processed, 0);          // Initilize atomice counter
}

// returns the approximate number of visted nodes
size_t visited(void) {
    return atomic_load(&queue.approximate_processed);
}

// Enques an item into the quee
void enqueue(void* item) {
    QNode* new_node = malloc(sizeof(QNode));
    (*new_node).value = item;
    (*new_node).next_node = NULL;

    mtx_lock(&queue.mutex);                                 // Lock the mutx
    if (queue.tail != NULL)
        (*queue.tail).next_node = new_node;
    else
        queue.head = new_node;
    queue.tail = new_node;

    cnd_signal(&queue.nonempty_cv);                         // Signal non empty queue
    mtx_unlock(&queue.mutex);                               // Unlock the mutx
}

// try to dequee; returns false if empty
bool tryDequeue(void** item) {
    mtx_lock(&queue.mutex);                                 // lock the mutx
    if (queue.head == NULL) { // if empty:
        mtx_unlock(&queue.mutex);                           // unlock mutx if empty
        return false;                                       // returns flase for empty
    } else { // if not empty:
        QNode* head_node = queue.head;   
        *item = (*head_node).value;
        queue.head = (*head_node).next_node;

        if (queue.head == NULL)
            queue.tail = NULL;
        queue.items_processed++;                            // increment items processed
        atomic_fetch_add(&queue.approximate_processed, 1);  // increment atomic processed
        free(head_node);                                    // free
        mtx_unlock(&queue.mutex);                           // unlock the mutx
        return true;                                        // succesful dequee
    }
}

// Dequee an item; blocks if empty
void* dequeue(void) {
    mtx_lock(&queue.mutex);                                 // lock the mutx
    while (queue.head == NULL)
        cnd_wait(&queue.nonempty_cv, &queue.mutex);         // wait for non empty queue
    
    QNode* head_node = queue.head;
    void* data = (*head_node).value;
    queue.head = (*head_node).next_node;

    if (queue.head == NULL)
        queue.tail = NULL;                                  // set tail <- NULL if empty

    queue.items_processed++;                                // increment items procesed
    atomic_fetch_add(&queue.approximate_processed, 1);      // increment atomic processed
    free(head_node);                                        // free
    mtx_unlock(&queue.mutex);                               // Unlock the mutx

    return data;                                            // return dequeued data
}

// Destroys the quee and releases memory
void destroyQueue(void) {
    QNode* temp_node = queue.head;                          // start from the head
    while (temp_node != NULL) {
        QNode* to_free = temp_node;                         // keep track of node to free
        temp_node = (*temp_node).next_node;                 // move to nxt
        free(to_free);                                      // free
    }
    mtx_destroy(&queue.mutex);                              // destroy the mutx
    cnd_destroy(&queue.nonempty_cv);                        // destroy the cond var
}
