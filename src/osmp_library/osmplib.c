#include "osmplib.h"

int g_fileDescriptor; //!< file descriptor for the shared memory
int g_rank = -1; //!< rank of the process
int g_isInitialized = FALSE; //!< flag to check if the library is initialized
OSMP_SharedMemory *g_sharedMemory = NULL; //!< pointer to the shared memory
pid_t g_pid; //!< process id of the process
FILE *g_logFile; //!< log file for all processes
FILE *g_processTempLog; //!< temporary log file for the process
char *g_tmpLogName; //!< name of the temporary log file
OSMP_RequestQueue g_requestRemoveQueue; //!< request queue for requests that are queued for removal


int get_OSMP_MAX_PAYLOAD_LENGTH(void) {
    return OSMP_MAX_PAYLOAD_LENGTH;
}

int get_OSMP_MAX_SLOTS(void) {
    return OSMP_MAX_SLOTS;
}

int get_OSMP_MAX_MESSAGES_PROC(void) {
    return OSMP_MAX_MESSAGES_PROC;
}

int get_OSMP_FAILURE(void) {
    return OSMP_FAILURE;
}

int get_OSMP_SUCCESS(void) {
    return OSMP_SUCCESS;
}


int OSMP_Init(const int *argc, char ***argv) {
    // Open shared memory to get the number of processes and close it again
    // set pid
    g_pid = getpid();
    char *shmName;
    OSMP_GetSharedMemoryName(&shmName);
    g_fileDescriptor = shm_open(shmName, O_RDWR, S_IRUSR | S_IWUSR); // "man chmod" for mode_t information
    if (g_fileDescriptor == -1) {
        perror("shm_open");
        return OSMP_FAILURE;
    }

    OSMP_SharedMemory *setupMemory;
    // map with wrong size to get number of processes
    setupMemory = mmap(NULL, sizeof(OSMP_SharedMemory), PROT_READ | PROT_WRITE, MAP_SHARED, g_fileDescriptor, 0);
    if (setupMemory == MAP_FAILED) {
        perror("mmap");
        return OSMP_FAILURE;
    }
    int numProcesses = setupMemory->numProcesses; //numProcesses gets read here
    int unmap = munmap(setupMemory, sizeof(OSMP_SharedMemory)); // unmap to map correct size again after
    if (unmap == -1){
        perror("OSMP_Init munmap");
        return OSMP_FAILURE;
    }

    // Open shared memory with the correct size
    int memory_size = OSMP_CalculateMemorySize(numProcesses);
    g_sharedMemory = mmap(NULL, (size_t)memory_size, PROT_READ | PROT_WRITE, MAP_SHARED, g_fileDescriptor, 0);
    if (g_sharedMemory == MAP_FAILED){
        perror("OSMP_Init mmap failed");
        return OSMP_FAILURE;
    }
    // Wait for the shared memory setup to be done
    sem_wait(&g_sharedMemory->sem_shared_setup_done);

    // Open log files (temporary and final log)
    if (g_sharedMemory->logVerbosity > 0) {
        // Open actual log file
        g_logFile = fopen(g_sharedMemory->logFilePath, "a");
        if (g_logFile == NULL) {
            perror("fopen shared memory log file");
            return OSMP_FAILURE;
        }
        // Open temporary process specific log file. Everything is logged into the tmp file and appended to real log file on finalize
        // path = OSMP_LOG_DIR + OSMP_TMP_LOG_NAME + pid + .log
        g_tmpLogName = OSMP_LOG_DIR;
        if (asprintf(&g_tmpLogName, "%s%s%d%s", g_tmpLogName, OSMP_TMP_LOG_PREFIX, getpid(), ".log") == -1) {
            perror("OSMP_Init asprintf");
            return OSMP_FAILURE;
        }
        g_processTempLog = fopen(g_tmpLogName, "a+");
        if (g_processTempLog == NULL) {
            perror("fopen process specific log file");
            return OSMP_FAILURE;
        }
    }
    // Initialize the request queue for requests that are queued for removal
    if (OSMP_RequestQueue_Init(&g_requestRemoveQueue) == OSMP_FAILURE) {
        perror("OSMP_Init -> OSMP_RequestQueue_Init");
        return OSMP_FAILURE;
    }

    // Shared memory and logging are ready to be used
    OSMP_Log("OSMP_Init()\n", 1);
    g_isInitialized = 1;
    if (OSMP_Rank(&g_rank) != OSMP_SUCCESS) {
        perror("OSMP_Init -> OSMP_Rank");
        OSMP_Log("Failure: OSMP_Init() -> OSMP_Rank\n", 3);
        return OSMP_FAILURE;
    }

    free(shmName);
    OSMP_Log("OSMP_Init() -> free(shmName)\n", 2);

    UNUSED(argc);
    UNUSED(argv);
    return OSMP_SUCCESS;
}

int OSMP_SizeOf(OSMP_Datatype datatype, unsigned int *size) {
    if (g_sharedMemory == NULL) {
        perror("shared memory not initialized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_SizeOf()\n", 1);
    switch (datatype) {
        case OSMP_SHORT:
            *size = sizeof(short);
            break;
        case OSMP_INT:
            *size = sizeof(int);
            break;
        case OSMP_LONG:
            *size = sizeof(long);
            break;
        case OSMP_UNSIGNED_CHAR:
            *size = sizeof(unsigned char);
            break;
        case OSMP_UNSIGNED:
            *size = sizeof(unsigned);
            break;
        case OSMP_UNSIGNED_SHORT:
            *size = sizeof(unsigned short);
            break;
        case OSMP_UNSIGNED_LONG:
            *size = sizeof(unsigned long);
            break;
        case OSMP_FLOAT:
            *size = sizeof(float);
            break;
        case OSMP_DOUBLE:
            *size = sizeof(double);
            break;
        case OSMP_BYTE:
            *size = sizeof(char);
            break;
        default:
            fprintf(stderr, "OSMP_SizeOf invalid datatype %d: %s\n", datatype, strerror(EINVAL));
            OSMP_Log("Failure: OSMP_SizeOf() -> invalid datatype\n", 3);
            return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_Size(int *size) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Size()\n", 1);
    OSMP_SharedMemory *ProcessData = g_sharedMemory;
    *size = ProcessData->numProcesses;
    return OSMP_SUCCESS;
}

int OSMP_Rank(int *rank) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Rank()\n", 1);
    if (g_pid == 0) {
        perror("OSMP_Rank pid not set");
        return OSMP_FAILURE;
    }
    if (getpid() != gettid()) {
        errno = EPERM;
        perror("OSMP_Rank called by non main thread");
        return OSMP_FAILURE;
    }

    if (g_rank != -1) {
        *rank = g_rank;
        return OSMP_SUCCESS;
    }

    int size;
    OSMP_Size(&size);
    // linear search for rank
    for (int i = 0; i < size; i++) {
        if (g_sharedMemory->Processes[i].pid == g_pid) {
            *rank = i;
            return OSMP_SUCCESS;
        }
    }

    errno = ESRCH;
    perror("OSMP_Rank rank not found");
    OSMP_Log("Failure: OSMP_Rank() -> rank not found\n", 3);
    return OSMP_FAILURE;
}

int OSMP_Send(const void *buf, int count, OSMP_Datatype datatype, int dest) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Send()\n", 1);
    if (dest < 0 || dest >= g_sharedMemory->numProcesses) {
        OSMP_Log("Failure: OSMP_Send() -> dest out of bounds\n", 3);
        errno = EINVAL;
        printf("dest: %d, numProcesses: %d\n", dest, g_sharedMemory->numProcesses);
        perror("OSMP_Send dest out of bounds");
        return OSMP_FAILURE;
    }
    if (count < 0) {
        OSMP_Log("Failure: OSMP_Send() -> count < 0\n", 3);
        errno = EINVAL;
        perror("OSMP_Send count < 0");
        return OSMP_FAILURE;
    }
    if (buf == NULL) {
        OSMP_Log("Failure: OSMP_Send() -> buf == NULL\n", 3);
        errno = EINVAL;
        perror("OSMP_Send buf is NULL");
        return OSMP_FAILURE;
    }

    // calculate msg size. datatypesize x count
    unsigned int messageSize, datatypeSize;
    if (OSMP_SizeOf(datatype, &datatypeSize) == OSMP_FAILURE) {
        perror("OSMP_Send -> OSMP_SizeOf");
        OSMP_Log("Failure: OSMP_Send() -> OSMP_SizeOf\n", 3);
        return OSMP_FAILURE;
    }
    messageSize = datatypeSize * (unsigned int)count;
    if (messageSize > OSMP_MAX_PAYLOAD_LENGTH) { //if msgsize bigger than allowed it gets reduced and fixed
        printf("OSMP_Send messageSize > OSMP_MAX_PAYLOAD_LENGTH. Size reduced to OSMP_MAX_PAYLOAD_LENGTH\n");
        OSMP_Log("OSMP_Send messageSize > OSMP_MAX_PAYLOAD_LENGTH. Size reduced to OSMP_MAX_PAYLOAD_LENGTH\n", 3);
        messageSize = OSMP_MAX_PAYLOAD_LENGTH;
        count = (int) (messageSize / datatypeSize);
    }


    int messageSlot;
    // get an open message slot from the ring buffer
    if (OSMP_RingBuffer_Pop(&g_sharedMemory->MsgSlotsRingBuf, &messageSlot) == OSMP_FAILURE) {
        perror("OSMP_Send -> OSMP_RingBuffer_Pop");
        OSMP_Log("Failure: OSMP_Send() -> OSMP_RingBuffer_Pop\n", 3);
        return OSMP_FAILURE;
    }
    // write message to slot
    g_sharedMemory->Messages[messageSlot].sender = g_rank;
    g_sharedMemory->Messages[messageSlot].dataCount = count;
    g_sharedMemory->Messages[messageSlot].datatype = datatype;
    memcpy(g_sharedMemory->Messages[messageSlot].payload, buf, (size_t)messageSize);

    // push message slot to destination mailbox
    if (OSMP_RingBuffer_Push(&g_sharedMemory->Processes[dest].Mailbox, &messageSlot) == OSMP_FAILURE) {
        perror("OSMP_Send -> OSMP_RingBuffer_Push");
        OSMP_Log("Failure: OSMP_Send() -> OSMP_RingBuffer_Push\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

int OSMP_Recv(void *buf, int count, OSMP_Datatype datatype, int *source, int *len) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Recv()\n", 1); // if count is negative
    if (count < 0) {
        OSMP_Log("Failure: OSMP_Recv() -> count < 0\n", 3);
        errno = EINVAL;
        perror("OSMP_Recv count < 0");
        return OSMP_FAILURE;
    }
    if (buf == NULL) {
        OSMP_Log("Failure: OSMP_Recv() -> buf == NULL\n", 3);
        errno = EINVAL;
        perror("OSMP_Recv buf is NULL");
        return OSMP_FAILURE;
    }

    int messageSlot;
    // get a message slot from own mailbox
    if (OSMP_RingBuffer_Pop(&g_sharedMemory->Processes[g_rank].Mailbox, &messageSlot) == OSMP_FAILURE) {
        perror("OSMP_Recv -> OSMP_RingBuffer_Pop");
        OSMP_Log("Failure: OSMP_Recv() -> OSMP_RingBuffer_Pop\n", 3);
        return OSMP_FAILURE;
    }

    // read message from slot
    *source = g_sharedMemory->Messages[messageSlot].sender;
    *len = g_sharedMemory->Messages[messageSlot].dataCount;
    if (*len > count) {
        *len = count;
    }
    // calculate msg size
    unsigned int messageSize;
    if (OSMP_SizeOf(datatype, &messageSize) == OSMP_FAILURE) {
        perror("OSMP_Recv -> OSMP_SizeOf");
        OSMP_Log("Failure: OSMP_Recv() -> OSMP_SizeOf\n", 3);
        return OSMP_FAILURE;
    }
    messageSize = messageSize * (unsigned int)(*len);
    memcpy(buf, g_sharedMemory->Messages[messageSlot].payload, (size_t)messageSize);

    // push message slot back to message slots ring buffer
    if (OSMP_RingBuffer_Push(&g_sharedMemory->MsgSlotsRingBuf, &messageSlot) == OSMP_FAILURE) {
        perror("OSMP_Recv -> OSMP_RingBuffer_Push");
        OSMP_Log("Failure: OSMP_Recv() -> OSMP_RingBuffer_Push\n", 3);
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_Finalize(void) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Finalize()\n", 1);

    // if the mailbox still contains messages, return them to the message slots ring buffer
    int messageSlot;

    while (OSMP_RingBuffer_isEmpty(&g_sharedMemory->Processes[g_rank].Mailbox) == FALSE) {
        if (OSMP_RingBuffer_Pop(&g_sharedMemory->Processes[g_rank].Mailbox, &messageSlot) == OSMP_FAILURE) {
            perror("OSMP_Finalize -> OSMP_RingBuffer_Pop");
            OSMP_Log("Failure: OSMP_Finalize() -> OSMP_RingBuffer_Pop\n", 3);
            return OSMP_FAILURE;
        }
        if (OSMP_RingBuffer_Push(&g_sharedMemory->MsgSlotsRingBuf, &messageSlot) == OSMP_FAILURE) {
            perror("OSMP_Finalize -> OSMP_RingBuffer_Push");
            OSMP_Log("Failure: OSMP_Finalize() -> OSMP_RingBuffer_Push\n", 3);
            return OSMP_FAILURE;
        }
    }

    // destroy the mailbox ring buffer of the current process
    if (OSMP_RingBuffer_Destroy(&g_sharedMemory->Processes[g_rank].Mailbox) == OSMP_FAILURE) {
        perror("OSMP_Finalize -> OSMP_RingBuffer_Destroy");
        OSMP_Log("Failure: OSMP_Finalize() -> OSMP_RingBuffer_Destroy\n", 3);
        return OSMP_FAILURE;
    }
    // decrement the number of processes, so that barrier can still be used
    g_sharedMemory->Barrier.maxProcesses--;

    // Empty the request queue for requests that are queued for removal
    if (pthread_mutex_lock(&g_requestRemoveQueue.queueMutex) != 0) {
        perror("OSMP_Finalize pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_Finalize() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    while (g_requestRemoveQueue.head != NULL) {
        OSMP_Request_t *request;
        OSMP_RequestQueue_Pop(&g_requestRemoveQueue, &request, FALSE);

        if (OSMP_Wait(request) != OSMP_SUCCESS) {
            perror("OSMP_Finalize -> OSMP_Wait");
            OSMP_Log("Failure: OSMP_Finalize() -> OSMP_Wait\n", 3);
            return OSMP_FAILURE;
        }

        OSMP_RemoveRequest((OSMP_Request) &request);
    }

    if (pthread_mutex_unlock(&g_requestRemoveQueue.queueMutex) != 0) {
        perror("OSMP_Finalize pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_Finalize() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    // copy the log file of the current process to the main log file and remove the temporary log file
    if (g_sharedMemory->logVerbosity > 0) {
        if (pthread_mutex_lock(&g_sharedMemory->mutex_logFile) != 0) {
            perror("OSMP_Log pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        fseek(g_processTempLog, 0, SEEK_SET);
        int c;
        while ((c = fgetc(g_processTempLog)) != EOF) {
            fputc(c, g_logFile);
        }

        fflush(g_logFile);
        if (remove(g_tmpLogName) != 0) {
            perror("OSMP_Finalize remove");
            OSMP_Log("Failure: OSMP_Finalize() -> remove\n", 3);
            return OSMP_FAILURE;
        }

        fclose(g_logFile);
        fclose(g_processTempLog);
        if (pthread_mutex_unlock(&g_sharedMemory->mutex_logFile) != 0) {
            perror("OSMP_Log pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
    } else {
        sleep(1);
    }

    if (munmap(g_sharedMemory, (size_t) OSMP_CalculateMemorySize(g_sharedMemory->numProcesses)) == -1) {
        perror("OSMP_Finalize munmap");
        OSMP_Log("Failure: OSMP_Finalize() -> munmap\n", 3);
        return OSMP_FAILURE;
    }

    close(g_fileDescriptor);

    g_isInitialized = 0;
    return OSMP_SUCCESS;
}

int OSMP_Barrier(void) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Barrier()\n", 1);

    int currentCycle, oldCancelState; // cycle starts at 0, and increments by one every time its called

    if (pthread_mutex_lock(&g_sharedMemory->Barrier.barrierMutex) != 0) {
        perror("OSMP_Barrier pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_Barrier() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    currentCycle = g_sharedMemory->Barrier.cycleCount; // save the current cycle

    if (gettid() == getpid()) { // only main threads are part of maxProcesses and should increment processCount
        g_sharedMemory->Barrier.processCount++;
    }

    // the last process to reach the barrier will signal all other processes
    if (g_sharedMemory->Barrier.processCount >= g_sharedMemory->Barrier.maxProcesses) {
        g_sharedMemory->Barrier.cycleCount++;
        g_sharedMemory->Barrier.processCount = 0;

        if (pthread_cond_broadcast(&g_sharedMemory->Barrier.allProcessesReady) != 0) {
            perror("OSMP_Barrier pthread_cond_broadcast");
            OSMP_Log("Failure: OSMP_Barrier() -> pthread_cond_broadcast\n", 3);
            pthread_mutex_unlock(&g_sharedMemory->Barrier.barrierMutex);
            return OSMP_FAILURE;
        }
    }
    else {
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldCancelState);

        while (currentCycle == g_sharedMemory->Barrier.cycleCount) {
            if (pthread_cond_wait(&g_sharedMemory->Barrier.allProcessesReady, &g_sharedMemory->Barrier.barrierMutex) != 0) {
                perror("OSMP_Barrier pthread_cond_wait");
                OSMP_Log("Failure: OSMP_Barrier() -> pthread_cond_wait\n", 3);
                pthread_mutex_unlock(&g_sharedMemory->Barrier.barrierMutex); // not sure here. is mutex owned after failure?
                pthread_setcancelstate(oldCancelState, NULL);
                return OSMP_FAILURE;
            }
        }
        pthread_setcancelstate(oldCancelState, NULL);
    }
    // unlock the mutex so the other processes can use the barrier
    if (pthread_mutex_unlock(&g_sharedMemory->Barrier.barrierMutex) != 0) {
        perror("OSMP_Barrier pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_Barrier() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

int OSMP_Gather(void *sendbuf, int sendcount, OSMP_Datatype sendtype, void *recvbuf, int recvcount, OSMP_Datatype recvtype, int recv) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Gather()\n", 1);
    // non-main threads are not allowed to call OSMP_Gather
    if (gettid() != getpid()) {
        errno = EPERM;
        perror("OSMP_Gather called by non main thread");
        OSMP_Log("Failure: OSMP_Gather() -> called by non main thread\n", 3);
        return OSMP_FAILURE;
    }

    // every process that calls gather sends a message, including the receiver
    unsigned int sendMessageSize;
    if (OSMP_SizeOf(sendtype, &sendMessageSize) == OSMP_FAILURE) {
        perror("OSMP_Gather -> OSMP_SizeOf");
        OSMP_Log("Failure: OSMP_Gather() -> OSMP_SizeOf\n", 3);
        return OSMP_FAILURE;
    }
    sendMessageSize *= (unsigned int)sendcount;
    if (sendMessageSize > OSMP_MAX_PAYLOAD_LENGTH) {
        perror("OSMP_Gather sendMessageSize > OSMP_MAX_PAYLOAD_LENGTH. Size reduced to OSMP_MAX_PAYLOAD_LENGTH"); 
        sendMessageSize = OSMP_MAX_PAYLOAD_LENGTH;
    }
    memcpy(g_sharedMemory->Processes[g_rank].gatherBuffer, sendbuf, (size_t)sendMessageSize);

    // wait for all processes to finish sending
    OSMP_Barrier();

    // the receiver process gathers all messages into recvbuf
    if (g_rank == recv) {
        unsigned int recvMessageSize;
        if (OSMP_SizeOf(recvtype, &recvMessageSize) == OSMP_FAILURE) {
            perror("OSMP_Gather -> OSMP_SizeOf");
            OSMP_Log("Failure: OSMP_Gather() -> OSMP_SizeOf\n", 3);
            return OSMP_FAILURE;
        }
        recvMessageSize *= (unsigned int)recvcount;

        for (int i = 0; i < g_sharedMemory->numProcesses; i++) {
            // Calculate the destination address in recvbuf
            void *dest = (char *)recvbuf + (unsigned int) i * recvMessageSize;
            // Copy the message from the gather buffer of each process
            memcpy(dest, g_sharedMemory->Processes[i].gatherBuffer, (size_t)recvMessageSize);
        }
    }

    // all processes wait for the receiver to finish gathering, to not overwrite the gather buffer on next gather
    OSMP_Barrier();

    return OSMP_SUCCESS;
}

int OSMP_ISend(const void *buf, int count, OSMP_Datatype datatype, int dest, OSMP_Request request) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_ISend()\n", 1);
    if (request == NULL) {
        fprintf(stderr, "Rank %d: OSMP_ISend request is NULL: %s\n", g_rank, strerror(EINVAL));
        OSMP_Log("Failure: OSMP_ISend() -> request is NULL\n", 3);
        return OSMP_FAILURE;
    }
    OSMP_Request_t *sendReq = request;
    if (pthread_mutex_lock(&sendReq->completedMutex) != 0) {
        perror("OSMP_ISend pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    // The request is queued for removal. It can't be used again
    if (sendReq->removeAfterUse == TRUE) {
        fprintf(stderr, "Rank %d: OSMP_ISend request is queued for removal. Cant be used again: %s\n", g_rank, strerror(EINVAL));
        OSMP_Log("Failure: OSMP_ISend() -> request is queued for removal\n", 3);
        return OSMP_FAILURE;
    }
    if (pthread_mutex_unlock(&sendReq->completedMutex) != 0) {
        perror("OSMP_ISend pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    // Lock the request mutex or wait until the request is not in use anymore and lock it then
    if (OSMP_LockRequestIfCompleted(sendReq) == OSMP_FAILURE) {
        fprintf(stderr, "Rank %d: OSMP_ISend request is in use: %s\n", g_rank, strerror(EINVAL));
        OSMP_Log("Failure: OSMP_ISend() -> OSMP_LockRequestIfCompleted\n", 3);
        return OSMP_FAILURE;
    }

    // Fill the request struct with the given parameters
    sendReq->buffer = (void*)buf; // The buffer is not copied, so the pointer is saved. Buffer can be reused after request is completed
    sendReq->count = count;
    sendReq->datatype = datatype;
    sendReq->destination = dest;
    if (pthread_mutex_lock(&sendReq->completedMutex) != 0) {
        perror("OSMP_ISend pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    sendReq->completed = FALSE;
    if (pthread_mutex_unlock(&sendReq->completedMutex) != 0) {
        perror("OSMP_ISend pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }
    // Create a new thread to send the message
    if (pthread_create(&sendReq->thread, NULL, OSMP_ISend_Thread, sendReq) != 0) {
        perror("OSMP_ISend pthread_create");
        OSMP_Log("Failure: OSMP_ISend() -> pthread_create\n", 3);
        return OSMP_FAILURE;
    }

    // Unlock the request mutex here, so the thread can lock it. No other thread can grab it in the meantime, since the request is marked as in use
    if (pthread_mutex_unlock(&sendReq->requestMutex) != 0) {
        perror("OSMP_ISend pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

void *OSMP_ISend_Thread(OSMP_Request voidRequest) {
    OSMP_Request_t *request = voidRequest;
    request->success = OSMP_FAILURE;

    // Lock the request mutex and do a normal send
    if (pthread_mutex_lock(&request->requestMutex) != 0) {
        perror("OSMP_ISend_Thread pthread_mutex_lock");
        return (void *)OSMP_FAILURE;
    }
    if (OSMP_Send(request->buffer, request->count, request->datatype, request->destination) == OSMP_FAILURE) {
        perror("OSMP_ISend_Thread -> OSMP_Send");
        return (void *)OSMP_FAILURE;
    }

    // Mark the request as completed
    if (pthread_mutex_lock(&request->completedMutex) != 0) {
        perror("OSMP_ISend_Thread pthread_mutex_lock");
        return (void *)OSMP_FAILURE;
    }
    request->completed = TRUE;
    request->success = OSMP_SUCCESS;

    if (pthread_mutex_unlock(&request->completedMutex) != 0) {
        perror("OSMP_ISend_Thread pthread_mutex_unlock");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }

    if (pthread_mutex_unlock(&request->requestMutex) != 0) {
        perror("OSMP_ISend_Thread pthread_mutex_unlock");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }

    return (void *)OSMP_SUCCESS; // implicit pthread_exit
}


int OSMP_IRecv(void *buf, int count, OSMP_Datatype datatype, int *source, int *len, OSMP_Request request) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_IRecv()\n", 1);
    if (request == NULL) {
        fprintf(stderr, "Rank %d: OSMP_IRecv request is NULL: %s\n", g_rank, strerror(EINVAL));
        OSMP_Log("Failure: OSMP_IRecv() -> request is NULL\n", 3);
        return OSMP_FAILURE;
    }
    OSMP_Request_t *recvReq = request;

    if (pthread_mutex_lock(&recvReq->completedMutex) != 0) {
        perror("OSMP_IRecv pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_IRecv() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    if (recvReq->removeAfterUse == TRUE) {
        fprintf(stderr, "Rank %d: OSMP_IRecv request is queued for removal. Cant be used again: %s\n", g_rank, strerror(EINVAL));
        OSMP_Log("Failure: OSMP_IRecv() -> request is queued for removal\n", 3);
        return OSMP_FAILURE;
    }
    if (pthread_mutex_unlock(&recvReq->completedMutex) != 0) {
        perror("OSMP_IRecv pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_IRecv() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    // Lock the mutex or wait until the request is not in use anymore and lock it then. Same as in OSMP_ISend
    if (OSMP_LockRequestIfCompleted(recvReq) == OSMP_FAILURE) {
        fprintf(stderr, "Rank %d: OSMP_IRecv request is in use: %s\n", g_rank, strerror(EINVAL));
        OSMP_Log("Failure: OSMP_IRecv() -> OSMP_LockRequestIfCompleted\n", 3);
        return OSMP_FAILURE;
    }

    // Fill the request struct with the given parameters
    recvReq->buffer = buf;
    recvReq->count = count;
    recvReq->datatype = datatype;
    recvReq->source = source;
    recvReq->length = len;
    if (pthread_mutex_lock(&recvReq->completedMutex) != 0) {
        perror("OSMP_IRecv pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_IRecv() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    recvReq->completed = FALSE;
    if (pthread_mutex_unlock(&recvReq->completedMutex) != 0) {
        perror("OSMP_IRecv pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_IRecv() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }
    // Create a new thread to receive the message
    if (pthread_create(&recvReq->thread, NULL, OSMP_IRecv_Thread, recvReq) != 0) {
        perror("OSMP_IRecv pthread_create");
        OSMP_Log("Failure: OSMP_IRecv() -> pthread_create\n", 3);
        return OSMP_FAILURE;
    }

    if (pthread_mutex_unlock(&recvReq->requestMutex) != 0) {
        perror("OSMP_IRecv pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_IRecv() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

// could have just done one thread function for both ISend and IRecv with a function pointer as argument
void *OSMP_IRecv_Thread(OSMP_Request voidRequest) {
    OSMP_Request_t *request = voidRequest;
    // Lock the request mutex and do a normal receive
    if (pthread_mutex_lock(&request->requestMutex) != 0) {
        perror("OSMP_IRecv_Thread pthread_mutex_lock");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }
    if (OSMP_Recv(request->buffer, request->count, request->datatype, request->source, request->length) == OSMP_FAILURE) {
        perror("OSMP_IRecv_Thread -> OSMP_Recv");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }

    // Mark the request as completed and check if it should be removed after use
    if (pthread_mutex_lock(&request->completedMutex) != 0) {
        perror("OSMP_IRecv_Thread pthread_mutex_lock");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }
    request->completed = TRUE;
    request->success = OSMP_SUCCESS;
    if (pthread_mutex_unlock(&request->completedMutex) != 0) {
        perror("OSMP_IRecv_Thread pthread_mutex_unlock");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }

    // Unlock and remove the request if it is queued for removal
    if (pthread_mutex_unlock(&request->requestMutex) != 0) {
        perror("OSMP_IRecv_Thread pthread_mutex_unlock");
        request->success = OSMP_FAILURE;
        return (void *)OSMP_FAILURE;
    }

    return (void *)OSMP_SUCCESS; // implicit pthread_exit
}

int OSMP_Test(OSMP_Request request, int *flag) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Test()\n", 1);
    if (request == NULL) {
        errno = EINVAL;
        perror("OSMP_Test request is NULL");
        return OSMP_FAILURE;
    }

    OSMP_Request_t *testReq = request;

    if (pthread_mutex_lock(&testReq->completedMutex) != 0) {
        perror("OSMP_Test pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_Test() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    *flag = testReq->completed;
    if (pthread_mutex_unlock(&testReq->completedMutex) != 0) {
        perror("OSMP_Test pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_Test() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

int OSMP_Wait(OSMP_Request request) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_Wait()\n", 1);
    if (request == NULL) {
        errno = EINVAL;
        perror("OSMP_Wait request is NULL");
        return OSMP_FAILURE;
    }

    OSMP_Request_t *waitReq = request;

    if (waitReq->alreadyJoined == TRUE) {
        return OSMP_SUCCESS;
    }

    if (pthread_join(waitReq->thread, NULL) != 0) {
        perror("OSMP_Wait pthread_join");
        OSMP_Log("Failure: OSMP_Wait() -> pthread_join\n", 3);
        return OSMP_FAILURE;
    }
    waitReq->alreadyJoined = TRUE;

    return OSMP_SUCCESS;
}

int OSMP_CreateRequest(OSMP_Request *request) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_CreateRequest()\n", 1);

    if (*request != NULL) {
        fprintf(stderr, "Rank %d: OSMP_CreateRequest: Request already in use: %s\n", g_rank, strerror(EINVAL));
        return OSMP_FAILURE;
    }

    OSMP_Request_t *newReq = malloc(sizeof(OSMP_Request_t));
    if (newReq == NULL) {
        fprintf(stderr, "Rank %d: OSMP_CreateRequest: malloc: %s\n", g_rank, strerror(errno));
        OSMP_Log("Failure: OSMP_CreateRequest() -> malloc\n", 3);
        return OSMP_FAILURE;
    }

    OSMP_Log("OSMP_CreateRequest() -> malloc\n", 2);
    *request = newReq;

    newReq->thread = 0;
    newReq->buffer = NULL;
    newReq->count = 0;
    newReq->datatype = OSMP_BYTE;
    newReq->destination = -1;
    newReq->source = NULL;
    newReq->length = NULL;
    newReq->completed = TRUE;
    newReq->success = OSMP_SUCCESS;
    newReq->removeAfterUse = FALSE;
    newReq->alreadyJoined = FALSE;
    if (OSMP_MutexInit(&newReq->requestMutex) == OSMP_FAILURE) {
        perror("OSMP_CreateRequest -> OSMP_MutexInit");
        OSMP_Log("Failure: OSMP_CreateRequest() -> OSMP_MutexInit\n", 3);
        return OSMP_FAILURE;
    }
    if (OSMP_MutexInit(&newReq->completedMutex) == OSMP_FAILURE) {
        perror("OSMP_CreateRequest -> OSMP_MutexInit");
        OSMP_Log("Failure: OSMP_CreateRequest() -> OSMP_MutexInit\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

int OSMP_RemoveRequest(OSMP_Request *request) {
    if (OSMP_IsLibraryInitialized() == OSMP_FAILURE) {
        perror("OSMP_Library not ready to be used. Not initialized or already finalized");
        return OSMP_FAILURE;
    }
    OSMP_Log("OSMP_RemoveRequest()\n", 1);
    if (*request == NULL) {
        fprintf(stderr, "Rank %d: OSMP_RemoveRequest: request is already NULL: %s\n", g_rank, strerror(EINVAL));
        return OSMP_SUCCESS;
    }

    if (pthread_mutex_lock(&g_requestRemoveQueue.queueMutex) != 0) {
        perror("OSMP_RemoveRequest pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    // Recursively remove requests that are queued for removal and are completed
    if (g_requestRemoveQueue.head != NULL && g_requestRemoveQueue.head->request->completed == TRUE) {
        OSMP_Request_t *queuedRequest;
        OSMP_RequestQueue_Pop(&g_requestRemoveQueue, &queuedRequest, FALSE);
        OSMP_RemoveRequest((OSMP_Request) &queuedRequest);
    }
    if (pthread_mutex_unlock(&g_requestRemoveQueue.queueMutex) != 0) {
        perror("OSMP_RemoveRequest pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    OSMP_Request_t *removeReq = *request;

    // First check if the request is still in use. If so, mark it for removal after use
    if (pthread_mutex_lock(&removeReq->completedMutex) != 0) {
        perror("OSMP_RemoveRequest pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    if (removeReq->completed == FALSE) {
        OSMP_RequestQueue_Push(&g_requestRemoveQueue, removeReq);
        if (pthread_mutex_unlock(&removeReq->completedMutex) != 0) {
            perror("OSMP_RemoveRequest pthread_mutex_unlock");
            OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_unlock\n", 3);
            return OSMP_FAILURE;
        }
        return OSMP_SUCCESS;
    }

    // If the request hasnt been joined yet, join it here before it is removed and cant be joined anymore
    if (pthread_mutex_lock(&removeReq->requestMutex) != 0) {
        perror("OSMP_RemoveRequest pthread_mutex_lock");
        OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_lock\n", 3);
        return OSMP_FAILURE;
    }
    if (removeReq->alreadyJoined == FALSE) {
        if (OSMP_Wait((OSMP_Request) removeReq) == OSMP_FAILURE) {
            perror("OSMP_RemoveRequest -> OSMP_Wait");
            OSMP_Log("Failure: OSMP_RemoveRequest() -> OSMP_Wait\n", 3);
            return OSMP_FAILURE;
        }
    }
    if (pthread_mutex_unlock(&removeReq->requestMutex) != 0) {
        perror("OSMP_RemoveRequest pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }

    // Clean up the request
    if (pthread_mutex_unlock(&removeReq->completedMutex) != 0) {
        perror("OSMP_RemoveRequest pthread_mutex_unlock");
        OSMP_Log("Failure: OSMP_RemoveRequest() -> pthread_mutex_unlock\n", 3);
        return OSMP_FAILURE;
    }
    errno = pthread_mutex_destroy(&removeReq->completedMutex);
    if (errno != 0) {
        fprintf(stderr, "Rank %d: OSMP_RemoveRequest: pthread_mutex_destroy completedMutex: %s\n", g_rank, strerror(errno));
        OSMP_Log("Failure: OSMP_RemoveRequest() -> OSMP_MutexDestroy\n", 3);
        return OSMP_FAILURE;
    }

    errno = pthread_mutex_destroy(&removeReq->requestMutex);
    if (errno != 0) {
        fprintf(stderr, "Rank %d: OSMP_RemoveRequest: pthread_mutex_destroy requestMutex: %s\n", g_rank, strerror(errno));
        OSMP_Log("Failure: OSMP_RemoveRequest() -> OSMP_MutexDestroy\n", 3);
        return OSMP_FAILURE;
    }

    free(removeReq);
    OSMP_Log("OSMP_RemoveRequest() -> free\n", 2);
    request = NULL;

    return OSMP_SUCCESS;
}

int OSMP_GetSharedMemoryName(char **name) {
    // this function cant log because it is called before the log file is opened
    char *sharedMemoryName;
    if (asprintf(&sharedMemoryName, "%s%d", OSMP_SHM_NAME, getppid()) == -1) {
        perror("OSMP_GetSharedMemoryName asprintf");
        return OSMP_FAILURE;
    }

    *name = sharedMemoryName;

    return OSMP_SUCCESS;
}

int OSMP_Log(const char *message, int level) {
    if (level > g_sharedMemory->logVerbosity) {
        return OSMP_SUCCESS;
    }
    char *timeString = OSMP_TimeStamp();
    if (fprintf(g_processTempLog, "%s PID %d \t %s", timeString, g_pid, message) < 0) {
        perror("OSMP_Log fprintf");
        return OSMP_FAILURE;
    }
    fflush(g_processTempLog);

    free(timeString);
    return OSMP_SUCCESS;
}

char *OSMP_TimeStamp(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    long milliseconds = tv.tv_usec / 100;
    char *milliString = malloc(sizeof(char) * 30);
    sprintf(milliString, "%ld", milliseconds);
    char* timeString = malloc(sizeof(char) * 50);
    strftime(timeString, 50, "%d.%m.%Y %H:%M:%S", localtime(&tv.tv_sec));
    strcat(timeString, ".");
    strcat(timeString, milliString);
    free(milliString);
    return timeString; // free this string after use
}

int OSMP_RingBuffer_Init(void *ringBuffer, int size) {
    if (size == OSMP_MAX_SLOTS) { // Initialize shared ring buffer
        OSMP_Shared_RingBuf *sharedRingBuffer = ringBuffer;
        sharedRingBuffer->size = size;
        sharedRingBuffer->readIndex = 0;
        sharedRingBuffer->writeIndex = 0; // start with a full buffer
        if (sem_init(&sharedRingBuffer->sem_messageCount, 1, OSMP_MAX_SLOTS) == -1) {
            perror("OSMP_RingBuffer_Init() sem_messageCount sem_init");
            return OSMP_FAILURE;
        }
        if (OSMP_MutexInit(&sharedRingBuffer->mutex_read) == OSMP_FAILURE) {
            perror("OSMP_RingBuffer_Init() mutex_read");
            return OSMP_FAILURE;
        }
        if (sem_init(&sharedRingBuffer->sem_emptyCount, 1, 0) == -1) {
            perror("OSMP_RingBuffer_Init() sem_write");
            return OSMP_FAILURE;
        }
        if (OSMP_MutexInit(&sharedRingBuffer->mutex_write) == OSMP_FAILURE) {
            perror("OSMP_RingBuffer_Init() mutex_write");
            return OSMP_FAILURE;
        }

        // fill the buffer with all message slots
        for (int i = 0; i < OSMP_MAX_SLOTS; i++) {
            sharedRingBuffer->messageAddresses[i] = i;
        }
        return OSMP_SUCCESS;
    }
    else if (size == OSMP_MAX_MESSAGES_PROC) { // Initialize process ring buffer
        OSMP_Process_RingBuf *ProcessMailRingBuffer = ringBuffer;
        ProcessMailRingBuffer->size = size;
        ProcessMailRingBuffer->readIndex = 0;
        ProcessMailRingBuffer->writeIndex = 0;
        if (sem_init(&ProcessMailRingBuffer->sem_messageCount, 1, 0) == -1) {
            perror("OSMP_RingBuffer_Init() -> sem_init(sem_messageCount)");
            return OSMP_FAILURE;
        }
        if (sem_init(&ProcessMailRingBuffer->sem_emptyCount, 1, OSMP_MAX_MESSAGES_PROC) == -1) {
            perror("OSMP_RingBuffer_Init() -> sem_init(sem_write)");
            return OSMP_FAILURE;
        }
        if (OSMP_MutexInit(&ProcessMailRingBuffer->mutex_write) == OSMP_FAILURE) {
            perror("OSMP_RingBuffer_Init() -> mutex_read");
            return OSMP_FAILURE;
        }
        // fill the buffer with -1 to indicate empty slots for potential bug detection
        for (int i = 0; i < OSMP_MAX_MESSAGES_PROC; i++) {
            ProcessMailRingBuffer->messageAddresses[i] = -1;
        }
        return OSMP_SUCCESS;
    }

    printf("Rank: %d unexpected Rinbuffer size: %d Func: %s\n", g_rank, __LINE__, __func__);
    return OSMP_FAILURE;
}

int OSMP_RingBuffer_Push(void *ringBuffer, const int *message) {
    if (*message < 0 || *message >= OSMP_MAX_SLOTS) {
        return OSMP_FAILURE;
    }

    if (*((int*)ringBuffer) == OSMP_MAX_SLOTS) { // size of all buffers is at the first position
        OSMP_Shared_RingBuf *sharedRingBuffer = ringBuffer;
        if (pthread_mutex_lock(&sharedRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Push() MsgBuf pthread_mutex_lock(mutex_write)");
            return OSMP_FAILURE;
        }
        if (sem_wait(&sharedRingBuffer->sem_emptyCount) == -1) {
            perror("OSMP_RingBuffer_Push() MsgBuf sem_wait(emptyCount)");
            return OSMP_FAILURE;
        }
        sharedRingBuffer->messageAddresses[sharedRingBuffer->writeIndex] = *message;
        sharedRingBuffer->writeIndex = (sharedRingBuffer->writeIndex + 1) % sharedRingBuffer->size; // circular buffer by modulo
        if (sem_post(&sharedRingBuffer->sem_messageCount) == -1) {
            perror("OSMP_RingBuffer_Push() MsgBuf sem_post(messageCount)");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&sharedRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Push() MsgBuf pthread_mutex_unlock(mutex_write)");
            return OSMP_FAILURE;
        }

        return OSMP_SUCCESS;
    }
    else if (*((int*)ringBuffer) == OSMP_MAX_MESSAGES_PROC) {
        OSMP_Process_RingBuf *ProcessMailRingBuffer = ringBuffer;
        if (pthread_mutex_lock(&ProcessMailRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Push() MailBuf pthread_mutex_lock(mutex_write)");
            return OSMP_FAILURE;
        }
        if (sem_wait(&ProcessMailRingBuffer->sem_emptyCount) == -1) {
            perror("OSMP_RingBuffer_Push() MailBuf sem_wait(emptyCount)");
            return OSMP_FAILURE;
        }
        ProcessMailRingBuffer->messageAddresses[ProcessMailRingBuffer->writeIndex] = *message;
        ProcessMailRingBuffer->writeIndex = (ProcessMailRingBuffer->writeIndex + 1) % ProcessMailRingBuffer->size;
        if (sem_post(&ProcessMailRingBuffer->sem_messageCount) == -1) {
            perror("OSMP_RingBuffer_Push() MailBuf sem_post(messageCount)");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&ProcessMailRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Push() MailBuf pthread_mutex_unlock(mutex_write)");
            return OSMP_FAILURE;
        }

        return OSMP_SUCCESS;
    }
    printf("Rank: %d reached Line: %d Func: %s\n", g_rank, __LINE__, __func__);
    printf("OSMP_RingBuffer_Push() unexpected ringBuffer size: %d\n", *((int*)ringBuffer));
    return OSMP_FAILURE;
}

int OSMP_RingBuffer_Pop(void *ringBuffer, int *message) {
    if (*((int*)ringBuffer) == OSMP_MAX_SLOTS) {
        OSMP_Shared_RingBuf *sharedRingBuffer = ringBuffer;
        if (pthread_mutex_lock(&sharedRingBuffer->mutex_read) != 0) {
            perror("OSMP_RingBuffer_Pop() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (sem_wait(&sharedRingBuffer->sem_messageCount) == -1) {
            perror("OSMP_RingBuffer_Pop() sem_wait");
            return OSMP_FAILURE;
        }
        *message = sharedRingBuffer->messageAddresses[sharedRingBuffer->readIndex];
        // bug detection. fill empty slots with -1. if we ever read a -1, we know something went wrong
        if (*message < 0 || *message >= OSMP_MAX_SLOTS) {
            perror("OSMP_RingBuffer_Pop() shared message slot out of bounds\n");
            return OSMP_FAILURE;
        }
        sharedRingBuffer->messageAddresses[sharedRingBuffer->readIndex] = -1;
        sharedRingBuffer->readIndex = (sharedRingBuffer->readIndex + 1) % sharedRingBuffer->size;

        if (sem_post(&sharedRingBuffer->sem_emptyCount) == -1) {
            perror("OSMP_RingBuffer_Pop() sem_post");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&sharedRingBuffer->mutex_read) != 0) {
            perror("OSMP_RingBuffer_Pop() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }

        return OSMP_SUCCESS;
    }
    else if (*((int*)ringBuffer) == OSMP_MAX_MESSAGES_PROC) {
        OSMP_Process_RingBuf *ProcessMailRingBuffer = ringBuffer;
        if (sem_wait(&ProcessMailRingBuffer->sem_messageCount) == -1) {
            perror("OSMP_RingBuffer_Pop() sem_wait");
            return OSMP_FAILURE;
        }
        *message = ProcessMailRingBuffer->messageAddresses[ProcessMailRingBuffer->readIndex];
        if (*message < 0 || *message >= OSMP_MAX_SLOTS) {
            perror("OSMP_RingBuffer_Pop() Process message slot out of bounds\n");
            return OSMP_FAILURE;
        }
        ProcessMailRingBuffer->messageAddresses[ProcessMailRingBuffer->readIndex] = -1;
        ProcessMailRingBuffer->readIndex = (ProcessMailRingBuffer->readIndex + 1) % ProcessMailRingBuffer->size;

        if (sem_post(&ProcessMailRingBuffer->sem_emptyCount) == -1) {
            perror("OSMP_RingBuffer_Pop() sem_post");
            return OSMP_FAILURE;
        }
        return OSMP_SUCCESS;
    }
    perror("OSMP_RingBuffer_Pop() unexpected ringBuffer size\n");
    return OSMP_FAILURE;
}

int OSMP_RingBuffer_Destroy(void *ringBuffer) {
    if (*((int*)ringBuffer) == OSMP_MAX_SLOTS) {
        OSMP_Shared_RingBuf *sharedRingBuffer = ringBuffer;
        if (sem_destroy(&sharedRingBuffer->sem_messageCount) == -1) {
            perror("OSMP_RingBuffer_Destroy() sem_destroy");
            return OSMP_FAILURE;
        }
        // lock and unlock just to make sure the mutex is not in use
        if (pthread_mutex_lock(&sharedRingBuffer->mutex_read) != 0) {
            perror("OSMP_RingBuffer_Destroy() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&sharedRingBuffer->mutex_read) != 0) {
            perror("OSMP_RingBuffer_Destroy() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        errno = pthread_mutex_destroy(&sharedRingBuffer->mutex_read);
        if (errno != 0) {
            fprintf(stderr, "Rank %d: OSMP_RingBuffer_Destroy() pthread_mutex_destroy read: %s\n", g_rank, strerror(errno));
            return OSMP_FAILURE;
        }
        if (sem_destroy(&sharedRingBuffer->sem_emptyCount) == -1) {
            perror("OSMP_RingBuffer_Destroy() sem_destroy");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_lock(&sharedRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Destroy() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&sharedRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Destroy() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        errno = pthread_mutex_destroy(&sharedRingBuffer->mutex_write);
        if (errno != 0) {
            fprintf(stderr, "Rank %d: OSMP_RingBuffer_Destroy() pthread_mutex_destroy write: %s\n", g_rank, strerror(errno));
            return OSMP_FAILURE;
        }

        return OSMP_SUCCESS;
    }
    else if (*((int*)ringBuffer) == OSMP_MAX_MESSAGES_PROC) {
        OSMP_Process_RingBuf *ProcessMailRingBuffer = ringBuffer;
        if (sem_destroy(&ProcessMailRingBuffer->sem_messageCount) == -1) {
            perror("OSMP_RingBuffer_Destroy() sem_destroy");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_lock(&ProcessMailRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Destroy() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&ProcessMailRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_Destroy() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        errno = pthread_mutex_destroy(&ProcessMailRingBuffer->mutex_write);
        if (errno != 0) {
            fprintf(stderr, "Rank %d: OSMP_RingBuffer_Destroy() pthread_mutex_destroy write: %s\n", g_rank, strerror(errno));
            return OSMP_FAILURE;
        }
        if (sem_destroy(&ProcessMailRingBuffer->sem_emptyCount) == -1) {
            perror("OSMP_RingBuffer_Destroy() sem_destroy");
            return OSMP_FAILURE;
        }

        return OSMP_SUCCESS;
    }
    errno = EINVAL;
    fprintf(stderr, "Rank %d: OSMP_RingBuffer_Destroy() Unknown Ring Buffer size: %s\n", g_rank, strerror(errno));
    return OSMP_FAILURE;
}

int OSMP_RingBuffer_isEmpty(void *ringBuffer) {
    if (*((int*)ringBuffer) == OSMP_MAX_SLOTS) {
        OSMP_Shared_RingBuf *sharedRingBuffer = ringBuffer;
        int semValue;
        if (pthread_mutex_lock(&sharedRingBuffer->mutex_read) != 0) {
            perror("OSMP_RingBuffer_isEmpty() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_lock(&sharedRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_isEmpty() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (sem_getvalue(&sharedRingBuffer->sem_messageCount, &semValue) == -1) {
            perror("OSMP_RingBuffer_isEmpty() sem_getvalue");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&sharedRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_isEmpty() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&sharedRingBuffer->mutex_read) != 0) {
            perror("OSMP_RingBuffer_isEmpty() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        if (semValue == 0) {
            return TRUE;
        }
    }
    else if (*((int*)ringBuffer) == OSMP_MAX_MESSAGES_PROC) {
        OSMP_Process_RingBuf *ProcessMailRingBuffer = ringBuffer;
        int semValue;
        if (pthread_mutex_lock(&ProcessMailRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_isEmpty() pthread_mutex_lock");
            return OSMP_FAILURE;
        }
        if (sem_getvalue(&ProcessMailRingBuffer->sem_messageCount, &semValue) == -1) {
            perror("OSMP_RingBuffer_isEmpty() sem_getvalue");
            return OSMP_FAILURE;
        }
        if (pthread_mutex_unlock(&ProcessMailRingBuffer->mutex_write) != 0) {
            perror("OSMP_RingBuffer_isEmpty() pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        if (semValue == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

int OSMP_CalculateMemorySize(int numProcesses) {
    int sharedMemorySize = (int)sizeof(OSMP_SharedMemory) + numProcesses * (int)sizeof(OSMP_Process);
    return sharedMemorySize;
}

int OSMP_semwait(sem_t *sem) {
    if (sem_wait(sem) == -1) {
        perror("OSMP_semwait");
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_semsignal(sem_t *sem) {
    if (sem_post(sem) == -1) {
        perror("OSMP_semsignal");
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_MutexInit(pthread_mutex_t *mutex) {
    pthread_mutexattr_t attr;
    if (pthread_mutexattr_init(&attr) != 0) {
        perror("OSMP_MutexInit pthread_mutexattr_init");
        return OSMP_FAILURE;
    }
    if (pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED) != 0) {
        perror("OSMP_MutexInit pthread_mutexattr_setpshared");
        return OSMP_FAILURE;
    }
    if (pthread_mutex_init(mutex, &attr) != 0) {
        perror("OSMP_MutexInit pthread_mutex_init");
        return OSMP_FAILURE;
    }
    if (pthread_mutexattr_destroy(&attr) != 0) {
        perror("OSMP_MutexInit pthread_mutexattr_destroy");
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

 int OSMP_CondInit(pthread_cond_t *cond) {
    pthread_condattr_t attr;
    if (pthread_condattr_init(&attr) != 0) {
        perror("OSMP_CondInit pthread_condattr_init");
        return OSMP_FAILURE;
    }
    if (pthread_condattr_setpshared(&attr, PTHREAD_PROCESS_SHARED) != 0) {
        perror("OSMP_CondInit pthread_condattr_setpshared");
        return OSMP_FAILURE;
    }
    if (pthread_cond_init(cond, &attr) != 0) {
        perror("OSMP_CondInit pthread_cond_init");
        return OSMP_FAILURE;
    }
    if (pthread_condattr_destroy(&attr) != 0) {
        perror("OSMP_CondInit pthread_condattr_destroy");
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_BarrierInit(OSMP_SharedMemory *sharedMemory) {
    if (OSMP_MutexInit(&sharedMemory->Barrier.barrierMutex) == OSMP_FAILURE) {
        perror("OSMP_MutexInit");
        return OSMP_FAILURE;
    }

    if (OSMP_CondInit(&sharedMemory->Barrier.allProcessesReady) == OSMP_FAILURE) {
        perror("OSMP_CondInit");
        return OSMP_FAILURE;
    }
    sharedMemory->Barrier.processCount = 0;
    sharedMemory->Barrier.cycleCount = 0;
    sharedMemory->Barrier.maxProcesses = sharedMemory->numProcesses;

    return OSMP_SUCCESS;
}

int OSMP_BarrierDestroy(OSMP_Barrier_t *barrier) {
    if (pthread_mutex_destroy(&barrier->barrierMutex) != 0) {
        perror("pthread_mutex_destroy");
        return OSMP_FAILURE;
    }

    if (pthread_cond_destroy(&barrier->allProcessesReady) != 0) {
        perror("pthread_cond_destroy");
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}

int OSMP_IsLibraryInitialized(void) {
    if (g_isInitialized == 0 || g_sharedMemory == NULL) {
        errno = EINVAL;
        fprintf(stderr, "Rank %d: OSMP_IsLibraryInitialized: Shared memory not initialized: %s\n", g_rank, strerror(errno));
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_RequestQueue_Init(OSMP_RequestQueue *queue) {
    queue->head = NULL;
    queue->tail = NULL;
    pthread_mutexattr_t queueMutexAttr;
    // Initialize a recursive mutex
    if (pthread_mutexattr_init(&queueMutexAttr) != 0) {
        perror("OSMP_RequestQueue_Init pthread_mutexattr_init");
        return OSMP_FAILURE;
    }
    if (pthread_mutexattr_settype(&queueMutexAttr, PTHREAD_MUTEX_RECURSIVE) != 0) {
        perror("OSMP_RequestQueue_Init pthread_mutexattr_settype");
        return OSMP_FAILURE;
    }
    if (pthread_mutexattr_setpshared(&queueMutexAttr, PTHREAD_PROCESS_SHARED) != 0) {
        perror("OSMP_RequestQueue_Init pthread_mutexattr_setpshared");
        return OSMP_FAILURE;
    }
    if (pthread_mutex_init(&queue->queueMutex, &queueMutexAttr) != 0) {
        perror("OSMP_RequestQueue_Init pthread_mutex_init");
        return OSMP_FAILURE;
    }
    if (pthread_mutexattr_destroy(&queueMutexAttr) != 0) {
        perror("OSMP_RequestQueue_Init pthread_mutexattr_destroy");
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int OSMP_RequestQueue_Push(OSMP_RequestQueue *queue, OSMP_Request_t *request) {
    if (queue == NULL || request == NULL) {
        errno = EINVAL;
        perror("OSMP_RequestQueue_Push");
        return OSMP_FAILURE;
    }

    if (pthread_mutex_lock(&queue->queueMutex) != 0) {
        perror("OSMP_RequestQueue_Push pthread_mutex_lock");
        return OSMP_FAILURE;
    }

    OSMP_RequestNode *node = malloc(sizeof(OSMP_RequestNode));
    if (node == NULL) {
        perror("OSMP_RequestQueue_Push malloc");
        return OSMP_FAILURE;
    }
    node->request = request;
    node->next = NULL;

    if (queue->head == NULL) {
        queue->head = node;
        queue->tail = node;
    } else {
        queue->tail->next = node;
        queue->tail = node;
    }

    if (pthread_mutex_unlock(&queue->queueMutex) != 0) {
        perror("OSMP_RequestQueue_Push pthread_mutex_unlock");
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;

}

int OSMP_RequestQueue_Pop(OSMP_RequestQueue *queue, OSMP_Request_t **request, pthread_t thread) {
    if (queue == NULL) {
        errno = EINVAL;
        perror("OSMP_RequestQueue_Pop");
        return OSMP_FAILURE;
    }

    if (pthread_mutex_lock(&queue->queueMutex) != 0) {
        perror("OSMP_RequestQueue_Pop pthread_mutex_lock");
        return OSMP_FAILURE;
    }

    if (queue->head == NULL) {
        if (pthread_mutex_unlock(&queue->queueMutex) != 0) {
            perror("OSMP_RequestQueue_Pop pthread_mutex_unlock");
            return OSMP_FAILURE;
        }
        perror("OSMP_RequestQueue_Pop: Queue is empty");
        return OSMP_FAILURE;
    }
    OSMP_RequestNode *node;
    // If no thread is given, pop the head
    if (thread == FALSE) {
        *request = queue->head->request;
        node = queue->head;
        queue->head = queue->head->next;
        if (queue->head == NULL) {
            queue->tail = NULL;
        }
    } else { // If a thread is given, pop the node with the given thread
        OSMP_RequestNode *prev = NULL;
        node = queue->head;
        while (node != NULL) {
            if (node->request->thread == thread) {
                *request = node->request;
                if (prev == NULL) { // node is the head
                    queue->head = queue->head->next;
                    if (queue->head == NULL) {
                        queue->tail = NULL;
                    }
                } else {
                    prev->next = node->next;
                }
                if (queue->tail == node) { // node is the tail
                    queue->tail = prev;
                }
                break;
            }
            prev = node;
            node = node->next;
        }
        if (node == NULL) {
            if (pthread_mutex_unlock(&queue->queueMutex) != 0) {
                perror("OSMP_RequestQueue_Pop pthread_mutex_unlock");
                return OSMP_FAILURE;
            }
            perror("OSMP_RequestQueue_Pop: Thread not found in queue");
            return OSMP_FAILURE;
        }
    }

    if (pthread_mutex_unlock(&queue->queueMutex) != 0) {
        perror("OSMP_RequestQueue_Pop pthread_mutex_unlock");
        return OSMP_FAILURE;
    }

    free(node);

    return OSMP_SUCCESS;
}

int OSMP_LockRequestIfCompleted(OSMP_Request request) {
    OSMP_Request_t *request_t = request;
    // Lock the mutex or wait until the request is not in use anymore and lock it then
    // Structure to prevent a thread to steal the mutex while it is being transferred to the thread
    int wait; // Flag to check if the request is already in use. Instead of checking completed in while() aswell, since it could change between the checks
    do {
        if (pthread_mutex_lock(&request_t->requestMutex) != 0) {
            perror("OSMP_ISend pthread_mutex_unlock");
            OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_unlock\n", 3);
            return OSMP_FAILURE;
        }
        wait = FALSE;
        if (request_t->completed == FALSE) { // this is to prevent a thread from stealing the mutex while it is being transferred to the thread
            wait = TRUE;
            if (pthread_mutex_unlock(&request_t->requestMutex) != 0) {
                perror("OSMP_ISend pthread_mutex_unlock");
                OSMP_Log("Failure: OSMP_ISend() -> pthread_mutex_unlock\n", 3);
                return OSMP_FAILURE;
            }
        }
    } while (wait == TRUE);

    return OSMP_SUCCESS;
}
