#include "osmp_run.h"
#include "../osmp_library/osmplib.h"

int main (int argc, char **argv) {
    OSMP_SharedMemory DataToShare, *SharedMemory;
    pid_t pid;
    FILE *logFileFD = NULL;
    int fileDescriptorMain, success, numProcesses = 0, logVerbosity = 0, numExecArgs = 0;
    void *addr;
    char *logFilePath, *executable, **execArgs;

    // delete old log files if they exist. This happens when the program crashes and the log file is not closed properly
    DeleteFilesWithPrefix(OSMP_LOG_DIR, OSMP_TMP_LOG_PREFIX);

    // check arguments and set variables accordingly
    if (CheckArguments(argc, argv, &numProcesses, &executable, &execArgs, &numExecArgs, &logVerbosity, &logFileFD,
                       &logFilePath) == OSMP_FAILURE) {
        errno = EINVAL;
        perror("CheckArguments");
        printf("Proper usage: ./osmp_run <numProcesses> [-L <logFile> [-V <logVerbosity>]] ./<osmp_executable> [args]\n");
        return OSMP_FAILURE;
    }

    DataToShare.numProcesses = numProcesses;
    DataToShare.logVerbosity = logVerbosity;
    if (logVerbosity > 0) {
        strcpy(DataToShare.logFilePath, logFilePath);
    }

    // create shared memory
    char *shmName;
    ParentShmName(&shmName);
    fileDescriptorMain = shm_open(shmName, O_CREAT | O_RDWR, 0666);
    if (fileDescriptorMain == -1) {
        perror("shm_open");
        LogRunner("Failure: main -> shm_open\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    // extend the size of the shared memory
    int memory_size = OSMP_CalculateMemorySize(numProcesses);
    if (ftruncate(fileDescriptorMain, memory_size) == -1) {
        perror("ftruncate");
        LogRunner("Failure: main -> ftruncate\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }

    // map shared memory
    addr = mmap(NULL, (size_t) memory_size, PROT_READ | PROT_WRITE, MAP_SHARED, fileDescriptorMain, 0);
    if (addr == MAP_FAILED) {
        perror("mmap");
        LogRunner("Failure: main -> mmap\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    SharedMemory = (OSMP_SharedMemory *) addr;
    // write shared data to shared memory
    memcpy(SharedMemory, &DataToShare, sizeof(DataToShare));


    // initialize semaphores and ring buffers in shared memory
    if (OSMP_MutexInit(&SharedMemory->mutex_logFile) == OSMP_FAILURE) {
        perror("osmp_run -> mutex_logFile -> OSMP_MutexInit");
        LogRunner("Failure: osmp_run -> main -> OSMP_MutexInit(mutex_logFile)\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (sem_init(&SharedMemory->sem_shared_setup_done, 1, 0) == -1) {
        perror("osmp_run -> sem_shared_setup_done -> sem_init");
        LogRunner("Failure: osmp_run -> main -> sem_init(sem_shared_setup_done)\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (OSMP_RingBuffer_Init(&SharedMemory->MsgSlotsRingBuf, OSMP_MAX_SLOTS) == OSMP_FAILURE) {
        perror("OSMP_RingBuffer_Init");
        LogRunner("Failure: main -> OSMP_RingBuffer_Init\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (sem_init(&SharedMemory->sem_shared_setup_done, 1, 0) == -1) {
        perror("osmp_run -> sem_shared_setup_done -> sem_init");
        LogRunner("Failure: osmp_run -> main -> sem_init(sem_shared_setup_done)\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (OSMP_BarrierInit(SharedMemory) == OSMP_FAILURE) {
        perror("osmp_run -> barrierInit");
        LogRunner("Failure: main -> barrierInit\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (logVerbosity > 0) {
        fclose(logFileFD);
    }

    // fork children
    for (int i = 0; i < numProcesses; i++) {
        pid = fork();
        if (pid == -1) {
            perror("fork");
            return OSMP_FAILURE;
        }
        if (pid > 0) {
            SharedMemory->Processes[i].pid = pid;
            SharedMemory->Processes[i].rank = i;
            if (OSMP_RingBuffer_Init(&SharedMemory->Processes[i].Mailbox, OSMP_MAX_MESSAGES_PROC) == OSMP_FAILURE) {
                perror("OSMP_RingBuffer_Init");
                return OSMP_FAILURE;
            }
        } else {
            break;
        }
    }

    if (pid > 0) {
        for (int i = 0; i < numProcesses; i++) {
            sem_post(&SharedMemory->sem_shared_setup_done);
        }
    }

    // execute the given executable in the children
    if (pid == 0) {
        execvp(executable, execArgs);
        perror("execvp");
        return OSMP_FAILURE;
    }

    // wait for the child processes to finish
    for (int j = 0; j < numProcesses; j++) {
        waitpid(SharedMemory->Processes[j].pid, NULL, 0);
    }
    printf("Parent waited for all children\n");
    if (logVerbosity > 0) {
        logFileFD = fopen(logFilePath, "a");
    }
    // clean up
    LogRunner("OSMP_RingBuffer_Destroy()\n", 1, logVerbosity, logFileFD);
    if (OSMP_RingBuffer_Destroy(&SharedMemory->MsgSlotsRingBuf) == OSMP_FAILURE) {
        perror("OSMP_RingBuffer_Destroy");
        LogRunner("Failure: main -> OSMP_RingBuffer_Destroy\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (sem_destroy(&SharedMemory->sem_shared_setup_done) == -1) {
        perror("osmp_run -> sem_shared_setup_done -> sem_destroy");
        LogRunner("Failure: main -> sem_destroy(sem_shared_setup_done)\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (pthread_mutex_destroy(&SharedMemory->mutex_logFile) != 0) {
        perror("osmp_run -> mutex_logFile -> pthread_mutex_destroy");
        LogRunner("Failure: main -> pthread_mutex_destroy(mutex_logFile)\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }
    if (OSMP_BarrierDestroy(&SharedMemory->Barrier) == OSMP_FAILURE) {
        perror("osmp_run -> BarrierDestroy");
        LogRunner("Failure: main -> BarrierDestroy\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }

    // unmap shared memory
    success = munmap(addr, (size_t) memory_size);
    if (success == -1) {
        perror("munmap");
        LogRunner("Failure: main -> munmap\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }

    // close shared memory, else file might still exist after program ends
    fileDescriptorMain = shm_unlink(shmName);
    if (fileDescriptorMain == -1) {
        perror("shm_unlink");
        LogRunner("Failure: main -> shm_unlink\n", 3, logVerbosity, logFileFD);
        return OSMP_FAILURE;
    }

    // free memory
    for (int i = 0; i <= numExecArgs; i++) {
        free(execArgs[i]);
    }
    LogRunner("main -> free(execArgs[i])\n", 2, logVerbosity, logFileFD);
    free(shmName);
    LogRunner("main -> free(shmName)\n", 2, logVerbosity, logFileFD);
    free(execArgs);
    LogRunner("main -> free(execArgs)\n", 2, logVerbosity, logFileFD);
    if (logFilePath != NULL) {
        free(logFilePath);
        LogRunner("main -> free(logFilePath)\n", 2, logVerbosity, logFileFD);
    }
    printf("Parent process PID %d successfully finished\n", getpid());
    if (logVerbosity > 0) {
        fclose(logFileFD);
    }

    return OSMP_SUCCESS;
}

int CheckArguments(int argc, char **argv, int *numProcesses, char **executable, char ***execArgs, int *numExecArgs, int *logVerbosity, FILE **logFileFD, char **logFilePath) {
    int success;
    int log_active = 0; // 0 = no logging, 2 = logging, 4 = logging with verbosity
    if (argc < 3) {
        perror("Not enough arguments");
        //OSMP_Log("Failure: CheckArguments -> Not enough arguments\n", 3);
        return OSMP_FAILURE;
    }

    // check process argument
    success = StrToIntMaxValue(argv[1], numProcesses, INT_MAX);
    if (success == OSMP_FAILURE) {
        perror("StrToIntMaxValue");
        //OSMP_Log("Failure: CheckArguments -> Indalid number of processes\n", 3);
        return OSMP_FAILURE;
    }

    // check logVerbosity argument
    if (strcmp(argv[2], "-L") == 0){
        log_active += 2;
        *logVerbosity = 1; // default logVerbosity level
        if (argc < 5){
            perror("Not enough arguments");
            //LogRunner("Failure: CheckArguments -> Not enough arguments\n", 3, *logVerbosity);
            return OSMP_FAILURE;
        }

        char *folder = OSMP_LOG_DIR;
        char *logFile = malloc((unsigned long)(strlen(folder) + strlen(argv[3]) + 1) * sizeof(char));
        logFile = strcpy(logFile, folder);
        strcat(logFile, argv[3]);
        *logFilePath = logFile;
        int logFileLength = (int) strlen(argv[3]);
        char *logFilePtr = argv[3];
        // check if the log file ends with ".txt" or ".log"
        if (logFilePtr[logFileLength - 4] != '.' || logFilePtr[logFileLength - 3] != 'l' || logFilePtr[logFileLength - 2] != 'o' || logFilePtr[logFileLength - 1] != 'g') {
            if (logFilePtr[logFileLength - 4] != '.' || logFilePtr[logFileLength - 3] != 't' || logFilePtr[logFileLength - 2] != 'x' || logFilePtr[logFileLength - 1] != 't') {
                perror("osmp_run -> logFile -> log file name does not end with .txt or .log");
                //LogRunner("Failure: CheckArguments -> Log file name does not end with .txt\n", 3, *logVerbosity);
                return OSMP_FAILURE;
            }
        }

        *logFileFD = fopen(logFile, "a");
        if (*logFileFD == NULL) {
            fprintf(stderr, "can't open %s: %s\n", logFile, strerror(errno));
            //LogRunner("Failure: CheckArguments -> Log file could not be opened\n", 3, *logVerbosity);
            return OSMP_FAILURE;
        }

        if (strcmp(argv[4], "-V") == 0){
            log_active += 2;
            if (argc < 7){
                perror("Not enough arguments");
                LogRunner("Failure: CheckArguments -> Not enough arguments\n", 3, *logVerbosity, *logFileFD);
                return OSMP_FAILURE;
            }
            success = StrToIntMaxValue(argv[5], logVerbosity, OSMP_MAX_VERBOSITY);
            if (success == OSMP_FAILURE) {
                perror("Invalid verbosity level");
                LogRunner("Failure: CheckArguments -> Invalid verbosity level\n", 3, *logVerbosity, *logFileFD);
                return OSMP_FAILURE;
            }
        }
    }

    // check executable argument
    int executable_index = 2 + log_active;
    *executable = argv[executable_index];
    if (access(*executable, X_OK) == -1) {
        perror("executable not found");
        LogRunner("Failure: CheckArguments -> Executable not found\n", 3, *logVerbosity, *logFileFD);
        return OSMP_FAILURE;
    }

    int num_exec_args = argc - executable_index - 1;
    *numExecArgs = num_exec_args;
    if (num_exec_args > OSMP_EXEC_MAX_ARGS) {
        perror("Too many exec arguments");
        LogRunner("Failure: CheckArguments -> Too many exec arguments\n", 3, *logVerbosity, *logFileFD);
        return OSMP_FAILURE;
    }

    // Copy the arguments for the executable
    int argv_index = (int)argc - num_exec_args;
    *execArgs = (char **) malloc((unsigned long)(num_exec_args + 2) * sizeof(char*)); // +2 for the executable name and the NULL terminator
    LogRunner("CheckArguments -> malloc\n", 2, *logVerbosity, *logFileFD);
    if (*execArgs == NULL) {
        perror("malloc");
        LogRunner("Failure: CheckArguments -> malloc\n", 3, *logVerbosity, *logFileFD);
        return OSMP_FAILURE;
    }
    (*execArgs)[0] = strdup(*executable);
    LogRunner("CheckArguments -> strdup\n", 2, *logVerbosity, *logFileFD);
    for (int i = 0; i < num_exec_args; i++) {
        (*execArgs)[i + 1] = strdup(argv[argv_index + i]);
        LogRunner("CheckArguments -> strdup\n", 2, *logVerbosity, *logFileFD);
        if ((*execArgs)[i] == NULL) {
            perror("strdup");
            LogRunner("Failure: CheckArguments -> strdup\n", 3, *logVerbosity, *logFileFD);
            return OSMP_FAILURE;
        }
    }
    (*execArgs)[num_exec_args + 1] = NULL; // Add NULL for execvp

    return OSMP_SUCCESS;
}

int StrToIntMaxValue(char *str, int *num, int max) {
    char *endptr;
    *num = (int) strtol(str, &endptr, 10);
    if (*num < 0 || *endptr != '\0') {
        perror("strtol");
        //OSMP_Log("Failure: StrToIntMaxValue -> strtol\n", 3);
        return OSMP_FAILURE;
    }
    if (*num > max) {
        perror("num > max");
        //OSMP_Log("Failure: StrToIntMaxValue -> num > max\n", 3);
        return OSMP_FAILURE;
    }
    return OSMP_SUCCESS;
}

int LogRunner(const char *message, int level, int logVerbosity, FILE *logFile) {
    if (level > logVerbosity) {
        return OSMP_SUCCESS;
    }
    char *timeString = OSMP_TimeStamp();
    if (fprintf(logFile, "%s osmp_runner \t %s", timeString, message) < 0) {
        perror("LogRunner fprintf");
        return OSMP_FAILURE;
    }
    fflush(logFile);

    free(timeString);
    return OSMP_SUCCESS;
}


int ParentShmName(char **name) {
    char *sharedMemoryName;
    if (asprintf(&sharedMemoryName, "%s%d", OSMP_SHM_NAME, getpid()) == -1) {
        perror("OSMP_GetSharedMemoryName asprintf");
        return OSMP_FAILURE;
    }
    *name = sharedMemoryName;

    return OSMP_SUCCESS;
}

void DeleteFilesWithPrefix(const char *directory, const char *prefix) {
    DIR *dir;
    struct dirent *entry;

    if ((dir = opendir(directory)) == NULL) {
        perror("opendir");
        exit(EXIT_FAILURE);
    }

    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, prefix, strlen(prefix)) == 0) {
            char filepath[1024];
            snprintf(filepath, sizeof(filepath), "%s/%s", directory, entry->d_name);
            if (unlink(filepath) == -1) {
                perror("unlink");
            } else {
                printf("Deleted: %s\n", filepath);
            }
        }
    }

    closedir(dir);
}
