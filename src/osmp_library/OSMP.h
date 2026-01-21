#ifndef OSMP_H
#define OSMP_H

/**
 * All OSMP functions return OSMP_SUCCESS on success.
 * Additional return values may be defined with justification (and documentation!).
 */
#define OSMP_SUCCESS 0

/**
 * On error, OSMP functions return OSMP_FAILURE.
 * Errors do not terminate the program (e.g., when a process sends a message to a non-existing process).
 */
#define OSMP_FAILURE ( !OSMP_SUCCESS )

typedef void* OSMP_Request;

/**
 * Maximum number of messages per process.
 */
#define OSMP_MAX_MESSAGES_PROC 16

/**
 * Maximum total number of messages that may exist system-wide.
 */
#define OSMP_MAX_SLOTS 512

/**
 * Maximum payload length of a message.
 */
#define OSMP_MAX_PAYLOAD_LENGTH 1024

/**
 * OSMP datatypes correspond to C datatypes.
 * They are used to specify the type of data to be sent/received with the OSMP functions.
 */
typedef enum OSMP_Datatype {
    OSMP_SHORT,         // short int
    OSMP_INT,           // int
    OSMP_LONG,          // long int
    OSMP_UNSIGNED_CHAR, // unsigned char
    OSMP_UNSIGNED,      // unsigned
    OSMP_UNSIGNED_SHORT,// unsigned short int
    OSMP_UNSIGNED_LONG, // unsigned long int
    OSMP_FLOAT,         // float
    OSMP_DOUBLE,        // double
    OSMP_BYTE           // char
} OSMP_Datatype;

/**
 * Returns the maximum payload length of a message.
 */
int get_OSMP_MAX_PAYLOAD_LENGTH(void);

/**
 * Returns the maximum total number of messages that may exist system-wide.
 */
int get_OSMP_MAX_SLOTS(void);

/**
 * Returns the maximum number of messages per process.
 */
int get_OSMP_MAX_MESSAGES_PROC(void);

/**
 * Returns the value of OSMP_FAILURE.
 */
int get_OSMP_FAILURE(void);

/**
 * Returns the value of OSMP_SUCCESS.
 */
int get_OSMP_SUCCESS(void);

/**
 * OSMP_SizeOf() returns the size of the given datatype in bytes in *size*.
 *
 * @param [in] datatype OSMP datatype
 * @param [out] size size of the datatype in bytes
 *
 * @return OSMP_SUCCESS on success; OSMP_FAILURE if the OSMP_Datatype does not exist
 */
int OSMP_SizeOf(OSMP_Datatype datatype, unsigned int *size);

/**
 * OSMP_Init() initializes the OSMP environment and enables access to the shared resources of the OSMP processes.
 * It must be called by every OSMP process at the beginning.
 * This call also releases the process' inbox.
 *
 * @param [in] argc pointer to argument count
 * @param [in] argv pointer to argument vector
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Init(const int *argc, char ***argv);

/**
 * OSMP_Size() returns in *size* the number of OSMP processes excluding the OSMP starter process.
 * This should match the number passed to the OSMP starter on the command line.
 *
 * @param [out] size number of OSMP processes
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Size(int *size);

/**
 * OSMP_Rank() returns in *rank the OSMP process number of the calling OSMP process from 0,…,np-1.
 *
 * @param [out] rank process number 0,…,np-1 of the current OSMP process
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Rank(int *rank);

/**
 * OSMP_Send() sends a message to the process with number dest.
 * The message consists of count elements of type datatype.
 * The message to be sent starts at address buf in the calling process.
 * The function is blocking, i.e., when it returns to the calling program, the copy operation is complete.
 *
 * @param [in] buf      start address of the buffer containing the message to send
 * @param [in] count    number of elements of the given type in the buffer
 * @param [in] datatype OSMP type of the data in the buffer
 * @param [in] dest     receiver number between 0,…,np-1
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Send(const void *buf, int count, OSMP_Datatype datatype, int dest);

/**
 * The calling process receives a message with at most count elements of the specified datatype.
 * The message is written to address buf of the calling process.
 * source stores the OSMP process number of the sending process and len stores the actual length of the received message in bytes.
 * The function is blocking, i.e., it waits until a message for the process is available.
 * When the function returns, the copy operation is complete.
 * After this call, the message is considered processed.
 *
 * @param [out] buf      start address of the buffer in the local memory of the calling process into which the message is copied
 * @param [in]  count    maximum number of elements of the given type that can be received
 * @param [in]  datatype OSMP type of the data in the buffer
 * @param [out] source   sender number between 0,…,np-1
 * @param [out] len      actual length of the received message in bytes
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Recv(void *buf, int count, OSMP_Datatype datatype, int *source, int *len);

/**
 * All OSMP processes must call this function before terminating.
 * It releases access to the shared resources.
 * Each process must first process all pending messages. This means the inbox is locked and all remaining messages are deleted.
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Finalize(void);

/**
 * This collective function blocks the calling process.
 * The processes continue only after all other processes have also reached the barrier.
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Barrier(void);

/** 
 * This function enables gather communication.
 * Multiple processes can send data to a single receiver process.
 *
 * @param [in]  sendbuf   pointer to the send buffer
 * @param [in]  sendcount number of elements in the send buffer
 * @param [in]  sendtype  OSMP datatype of the elements in the send buffer
 * @param [out] recvbuf   pointer to the receive buffer
 * @param [in]  recvcount number of elements in the receive buffer
 * @param [in]  recvtype  OSMP datatype of the elements in the receive buffer
 * @param [in]  recv      1 if the calling process is the receiver, otherwise 0
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Gather(void *sendbuf, int sendcount, OSMP_Datatype sendtype, void *recvbuf, int recvcount, OSMP_Datatype recvtype, int recv);

/**
 * Sends a message analogous to OSMP_Send().
 * However, the function returns immediately without ensuring that the message has been copied (non-blocking send).
 *
 * @param [in]      buf start address of the buffer containing the message to send
 * @param [in]      count number of elements of the given type in the buffer
 * @param [in]      datatype OSMP type of the data in the buffer
 * @param [in]      dest PID of the receiver between 0, …, np-1
 * @param [in, out] request pointer to an internal data structure that can later be used to query whether the operation has completed
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_ISend(const void *buf, int count, OSMP_Datatype datatype, int dest, OSMP_Request request);

/**
 * Receives a message analogous to OSMP_Recv().
 * However, the function returns immediately without ensuring that the message has been copied (non-blocking receive).
 *
 * @param [out]     buf start address of the memory area where the received message should be stored
 * @param [in]      count number of elements of the given type that can be received
 * @param [in]      datatype OSMP type of the data in the buffer
 * @param [out]     source PID of the sender between 0, …, np-1
 * @param [out]     len actual length of the received message in bytes
 * @param [in, out] request pointer to a data structure that can later be used to query whether the operation has completed
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_IRecv(void *buf, int count, OSMP_Datatype datatype, int *source, int *len, OSMP_Request request);

/**
 * Tests whether the operation associated with the request has completed.
 * This function is non-blocking, i.e., it does not wait for the operation associated with request to finish.
 *
 * @param [in]  request pointer to the structure that specifies a non-blocking operation
 * @param [out] flag indicates the status of the operation
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Test(OSMP_Request request, int *flag);

/**
 * Waits until the non-blocking operation associated with the request has completed.
 * The function blocks until this is the case.
 *
 * @param [in] request pointer to the structure that specifies a non-blocking operation
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_Wait(OSMP_Request request);

/**
 * Creates an OSMP_Request.
 * An OSMP_Request is used to track non-blocking operations.
 *
 * @param [out] request pointer to a request
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_CreateRequest(OSMP_Request *request);

/**
 * Deletes an OSMP_Request.
 *
 * @param [in] request pointer to a request
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_RemoveRequest(OSMP_Request *request);

/**
 * Returns the name of the shared memory region.
 *
 * @param [out] name name of the shared memory region
 *
 * @return OSMP_SUCCESS on success, otherwise OSMP_FAILURE
 */
int OSMP_GetSharedMemoryName(char **name);

#endif /* OSMP_H */
