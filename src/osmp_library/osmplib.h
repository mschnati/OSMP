#ifndef OSMPLIB_H
#define OSMPLIB_H

#include "OSMP.h"

/**
 * This macro marks an unused parameter to avoid compiler warnings.
 */
#define UNUSED(x) { (void)(x); }
#define _GNU_SOURCE

#include <sys/mman.h>
#include <sys/stat.h>        /* For mode constants */
#include <fcntl.h>           /* For O_* constants */
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#include <limits.h>
#include <sys/time.h>


#define OSMP_SHM_NAME "/osmp_"
#define OSMP_TMP_LOG_PREFIX "tmp_"
#define OSMP_MAX_VERBOSITY 3
#define OSMP_EXEC_MAX_ARGS 50
#define OSMP_LOG_DIR "../log/"
#define TRUE 1
#define FALSE 0

/**
 * @brief Struct for OSMP_Barrier to synchronize processes at a barrier
 */
typedef struct {
    int cycleCount; //!< The predicate. The number of cycles the barrier has been used
    int processCount; //!< The number of processes that have reached the barrier
    int maxProcesses; //!< The maximum number of processes that should reach the barrier
    pthread_mutex_t barrierMutex; //!< Mutex to access the barrier
    pthread_cond_t allProcessesReady; //!< Condition to signal that all processes have reached the barrier
} OSMP_Barrier_t;

/**
 * @brief Struct for the Processes Mailbox as a Ring Buffer
 */
typedef struct {
    int size; //!< Size of the buffer
    int readIndex; //!< Index to read from
    int writeIndex; //!< Index to write to
    sem_t sem_messageCount; //!< Semaphore to count the number of messages in the buffer
    sem_t sem_emptyCount; //!< Semaphore to count the number of empty slots in the buffer
    pthread_mutex_t mutex_write; //!< Mutex to write to the buffer
    int messageAddresses[OSMP_MAX_MESSAGES_PROC]; //!< Array of address slots of the received messages
} OSMP_Process_RingBuf;
/**
 * @brief Struct for the shared Ring Buffer to manage empty message slots
 */
typedef struct {
    int size; //!< Size of the buffer
    int readIndex; //!< Index to read from
    int writeIndex; //!< Index to write to
    sem_t sem_messageCount; //!< Semaphore to count the number of messages in the buffer
    sem_t sem_emptyCount; //!< Semaphore to count the number of empty slots in the buffer
    pthread_mutex_t mutex_read; //!< Mutex to read from the buffer
    pthread_mutex_t mutex_write; //!< Mutex to write to the buffer
    int messageAddresses[OSMP_MAX_SLOTS]; //!< Array of empty message slots
} OSMP_Shared_RingBuf;
/**
 * @brief Struct for each process in the shared memory
 */
typedef struct {
    int rank; //!< Rank of the process
    pid_t pid; //!< Process ID
    OSMP_Process_RingBuf Mailbox; //!< Mailbox of the process as a Ring Buffer
    char gatherBuffer[OSMP_MAX_PAYLOAD_LENGTH]; //!< Buffer for the gather operation
} OSMP_Process;
/**
 * @brief Struct for the message to be sent and received
 */
typedef struct {
    int sender; //!< Rank of the sender
    int dataCount; //!< Number of data elements
    OSMP_Datatype datatype; //!< Datatype of the sent data
    char payload[OSMP_MAX_PAYLOAD_LENGTH]; //!< Payload of the message
} OSMP_Message;
/**
 * @brief Struct for the shared memory region
 */
typedef struct {
    int numProcesses; //!< Number of processes
    int logVerbosity; //!< Verbosity level for the log file
    char logFilePath[PATH_MAX]; //!< Path to the log file
    sem_t sem_shared_setup_done; //!< Semaphore to signal that the shared memory setup is done
    pthread_mutex_t mutex_logFile; //!< Mutex to access the log file
    OSMP_Barrier_t Barrier; //!< Barrier to synchronize processes
    OSMP_Shared_RingBuf MsgSlotsRingBuf; //!< Ring Buffer for the message slots
    OSMP_Message Messages[OSMP_MAX_SLOTS]; //!< Array of messages
    OSMP_Process Processes[]; //!< Array of processes
} OSMP_SharedMemory;
/**
 * @brief Struct for the request to be sent or received
 */
typedef struct {
    void *buffer; //!< Buffer to send or receive the data
    OSMP_Datatype datatype; //!< Datatype of the data
    int count; //!< Number of data elements
    int destination; //!< Rank of the destination
    int *source; //!< Rank of the source
    int *length; //!< Length of the received data
    int completed; //!< Flag to indicate if the request has been completed
    int success; //!< Flag to indicate if the request was successful
    int removeAfterUse; //!< Flag to indicate if the request will be removed after use
    int alreadyJoined; //!< Flag to indicate if the thread has already been joined
    pthread_t thread; //!< Thread using the request
    pthread_mutex_t requestMutex; //!< Mutex to access the request
    pthread_mutex_t completedMutex; //!< Mutex to access the completed or RemoveAfterUse flag
} OSMP_Request_t;
/**
 * @brief Struct for the Node in the Request Queue
 */
typedef struct OSMP_RequestNode OSMP_RequestNode;
struct OSMP_RequestNode{
    OSMP_RequestNode *next; //!< Pointer to the next node
    OSMP_Request_t *request; //!< Request in the node
};
/**
 * @brief Struct for the Request Queue
 */
typedef struct {
    OSMP_RequestNode *head; //!< Pointer to the head of the queue
    OSMP_RequestNode *tail; //!< Pointer to the tail of the queue
    pthread_mutex_t queueMutex; //!< Recursive Mutex to access the queue and allow for recursive removal
} OSMP_RequestQueue;

/**
 * @brief Returns the Timestamp of the current time as a string
 * @return char* The Timestamp of the current time as a string
 */
char *OSMP_TimeStamp(void);

/**
 * @brief Logs a message to the log file, if the logging level is high enough
 * @param [in] message The message to be logged
 * @param [in] level The logging level of the message
 * @return int OSMP_SUCCESS if the message was logged successfully, OSMP_FAILURE if the logging level is too low
 */
int OSMP_Log(const char *message, int level);


/**
 * @brief Initializes the Ring Buffer
 * @param [in] ringBuffer Buffer to be initialized
 * @param [out] size Size of the buffer
 * @return int OSMP_SUCCESS if the buffer was initialized successfully, OSMP_FAILURE otherwise
 */
int OSMP_RingBuffer_Init(void *ringBuffer, int size);

/**
 * @brief Pushes a message to the Ring Buffer
 * @param [in] ringBuffer Ring Buffer to push the message to
 * @param [in] message The message to be pushed
 * @return int OSMP_SUCCESS if the message was pushed successfully, OSMP_FAILURE otherwise
 */
int OSMP_RingBuffer_Push(void *ringBuffer, const int *message);

/**
 * @brief Pops a message from the Ring Buffer
 * @param [in] ringBuffer Ring Buffer to pop the message from
 * @param [out] message The popped message
 * @return int OSMP_SUCCESS if the message was popped successfully, OSMP_FAILURE otherwise
 */
int OSMP_RingBuffer_Pop(void *ringBuffer, int *message);

/**
 * @brief Destroys the Ring Buffers semaphores
 * @param [in] ringBuffer Ring Buffer to be destroyed
 * @return int OSMP_SUCCESS if the buffer was destroyed successfully, OSMP_FAILURE otherwise
 */
int OSMP_RingBuffer_Destroy(void *ringBuffer);

/**
 * @brief Checks if the Ring Buffer is empty
 * @param [in] ringBuffer Ring Buffer to be checked
 * @return TRUE if the buffer is empty, FALSE otherwise
 */
int OSMP_RingBuffer_isEmpty(void *ringBuffer);

/**
 * @brief Calculates the size of the shared memory region
 * @param [in] numProcesses Number of processes
 * @return int The size of the shared memory region
 */
int OSMP_CalculateMemorySize(int numProcesses);

/**
 * @brief Encapsulates the sem_wait syscall
 * @param [in] sem The semaphore to wait for
 * @return int OSMP_SUCCESS if the semaphore was successfully waited for, OSMP_FAILURE otherwise
 */
int OSMP_semwait(sem_t *sem);

/**
 * @brief Encapsulates the sem_post syscall
 * @param [in] sem The semaphore to signal
 * @return int OSMP_SUCCESS if the semaphore was successfully signaled, OSMP_FAILURE otherwise
 */
int OSMP_semsignal(sem_t *sem);

/**
 * @brief Initializes a pthread mutex
 * @param [out] mutex The mutex to be initialized
 * @return int OSMP_SUCCESS if the mutex was successfully initialized, OSMP_FAILURE otherwise
 */
int OSMP_MutexInit(pthread_mutex_t *mutex);

/**
 * @brief Initializes a pthread condition
 * @param [out] cond The condition to be initialized
 * @return int OSMP_SUCCESS if the condition was successfully initialized, OSMP_FAILURE otherwise
 */
int OSMP_CondInit(pthread_cond_t *cond);

/**
 * @brief Initializes the Barrier in the shared memory
 * @param [out] sharedMemory pointer to the shared memory
 * @return int OSMP_SUCCESS if the barrier was initialized successfully, OSMP_FAILURE otherwise
 */
int OSMP_BarrierInit(OSMP_SharedMemory *sharedMemory);

/**
 * @brief Destroys the Barrier in the shared memory
 * @param [in] barrier pointer to the shared memory
 * @return int OSMP_SUCCESS if the barrier was destroyed successfully, OSMP_FAILURE otherwise
 */
int OSMP_BarrierDestroy(OSMP_Barrier_t *barrier);

/**
 * @brief Checks if the Process is ready to use OSMP_Library functions
 * @return int OSMP_SUCCESS if the process is ready, OSMP_FAILURE otherwise
 */
int OSMP_IsLibraryInitialized(void);

/**
 * @brief Thread start function to send a message without blocking
 * @param [in] request The request to be sent
 * @return OSMP_SUCCESS if the message was sent successfully, OSMP_FAILURE otherwise
 */
void *OSMP_ISend_Thread(OSMP_Request request);

/**
 * @brief Thread start function to receive a message without blocking
 * @param [in] request The request to be received
 * @return OSMP_SUCCESS if the message was received successfully, OSMP_FAILURE otherwise
 */
void *OSMP_IRecv_Thread(OSMP_Request request);

/**
 * @brief Initializes the Request Queue
 * @param [out] queue The queue to be initialized
 * @return OSMP_SUCCESS if the queue was initialized successfully, OSMP_FAILURE otherwise
 */
int OSMP_RequestQueue_Init(OSMP_RequestQueue *queue);

/**
 * @brief Pushes a request to the Request Queue
 * @param [in] queue The queue to push the request to
 * @param [in] request The request to be pushed
 * @return OSMP_SUCCESS if the request was pushed successfully, OSMP_FAILURE otherwise
 */
int OSMP_RequestQueue_Push(OSMP_RequestQueue *queue, OSMP_Request_t *request);

/**
 * @brief Pops a request from the Request Queue
 * @param [in] queue The queue to pop the request from
 * @param [out] request The popped request. First request in the queue if thread is FALSE
 * @param [out] thread The thread using the request. To identify the request to be popped
 * @return OSMP_SUCCESS if the request was popped successfully, OSMP_FAILURE otherwise
 */
int OSMP_RequestQueue_Pop(OSMP_RequestQueue *queue, OSMP_Request_t **request, pthread_t thread);

/**
 * @brief Locks a request if it has been completed. This function is blocking until the request has been completed
 * @param [in] request The request to be locked
 * @return OSMP_SUCCESS if the request was locked successfully, OSMP_FAILURE otherwise
 */
int OSMP_LockRequestIfCompleted(OSMP_Request request);
#endif // OSMPLIB_H
