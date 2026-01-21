//
// Created by Schnati on 19.06.2024.
//
#include "../osmp_library/osmplib.h"

/**
 * @brief This executable tests every function of the OSMP library multiple times. Numbes of Pocesses must be even.
 * @param argc [in] The number of arguments
 * @param argv [in] The arguments. argv[1] the number of messages to send (default 1).
 * @return OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char *argv[]) {
    int size, source, rank, len, numMessages = 1;
    int *gatherBuffer = NULL;
    if (argc >= 2) {
        numMessages = atoi(argv[1]);
    }
    if (OSMP_Init(&argc, &argv) != OSMP_SUCCESS) {
        perror("OSMP_Init failed");
        return OSMP_FAILURE;
    }
    if (OSMP_Size(&size) != OSMP_SUCCESS) {
        perror("OSMP_Size failed");
        return OSMP_FAILURE;
    }
    if (OSMP_Rank(&rank) != OSMP_SUCCESS) {
        perror("OSMP_Rank failed");
        return OSMP_FAILURE;
    }


    int message = rank;
    int recvMessage = 0;
    int messagesReceived[size];
    for (int i = 0; i < size; i++) {
        messagesReceived[i] = 0;
    }

    for (int i = 0; i < numMessages; i++) {
        for (int j = 0; j < size; j++) {
            //int dest = (j + rank) % size;
            if (j != rank) {
                if (OSMP_Send(&message, 1, OSMP_INT, j) != OSMP_SUCCESS) {
                    perror("OSMP_Send failed");
                    OSMP_Log("Failure: OSMP_Send failed\n", 3);
                    return OSMP_FAILURE;
                }

                if (OSMP_Recv(&recvMessage, 1, OSMP_INT, &source, &len) != OSMP_SUCCESS) {
                    perror("OSMP_Recv failed");
                    OSMP_Log("Failure: OSMP_Recv failed\n", 3);
                    return OSMP_FAILURE;
                }

                if (recvMessage != source) {
                    printf("Error: Process %02d received %02d from %02d\n", rank, recvMessage, source);
                    printf("Expected: %02d\n", source);
                    return OSMP_FAILURE;
                }
                messagesReceived[source]++;
//                printf("Process %02d received %02d from %02d\n", rank, recvMessage, source);
            }
        }
    }
    for (int i = 0; i < size; i++) {
        if (i != rank) {
            if (messagesReceived[i] != numMessages) {
                printf("Error Send: Process %02d received %d messages from %02d\n", rank, messagesReceived[i], i);
                printf("Expected: %d\n", numMessages);
                return OSMP_FAILURE;
            }
        }
    }
    printf("Rank %2d Send/Recv All to All Successful\n", rank);

    if (OSMP_Barrier() != OSMP_SUCCESS) {
        perror("OSMP_Barrier failed");
        return OSMP_FAILURE;
    }
    if (rank == 0) {
        gatherBuffer = malloc((size_t)size * sizeof(int));
    }
    if (OSMP_Gather(&message, 1, OSMP_INT, gatherBuffer, 1, OSMP_INT, 0) != OSMP_SUCCESS) {
        perror("OSMP_Gather failed");
        return OSMP_FAILURE;
    }
    if (rank == 0) {
        for (int i = 0; i < size; i++) {
            if (gatherBuffer[i] != i) {
                printf("Error: Process %02d received %02d from %02d\n", rank, gatherBuffer[i], i);
                printf("Expected: %02d\n", i);
                return OSMP_FAILURE;
            }
        }
        free(gatherBuffer);
        printf("Rank %2d Gather Successful\n", rank);
    }

    OSMP_Request requests[size];
    for (int i = 0; i < size; i++) {
        requests[i] = NULL;
        if (i == rank) {
            continue;
        }
        OSMP_CreateRequest(&requests[i]);
        messagesReceived[i] = 0;
    }

    for (int i = 0; i < numMessages; i++) {
        for (int j = 0; j < size; j++) {
            if (j == rank) {
                continue;
            }
            if (OSMP_ISend(&message, 1, OSMP_INT, j, requests[j]) != OSMP_SUCCESS) {
                perror("OSMP_Send failed");
                return OSMP_FAILURE;
            }

            if (OSMP_Recv(&recvMessage, 1, OSMP_INT, &source, &len) != OSMP_SUCCESS) {
                perror("OSMP_Recv failed");
                return OSMP_FAILURE;
            }

            if (recvMessage != source) {
                printf("Error: Process %02d received %02d from %02d\t", rank, recvMessage, source);
                printf("Expected: %02d\n", source);
                return OSMP_FAILURE;
            }
            messagesReceived[source]++;
//            printf("Process %2d received %2d from %2d\n", rank, recvMessage, source);

            OSMP_RemoveRequest(&requests[j]);
        }
    }
    for (int i = 0; i < size; i++) {
        if (i != rank) {
            if (messagesReceived[i] != numMessages) {
                printf("Error ISend: Process %02d received %d messages from %02d\n", rank, messagesReceived[i], i);
                printf("Expected: %d\n", numMessages);
                return OSMP_FAILURE;
            }
        }
    }
    printf("Rank %2d ISend/Recv All to All Successful\n", rank);
    if (OSMP_Barrier() != OSMP_SUCCESS) {
        perror("OSMP_Barrier failed");
        return OSMP_FAILURE;
    }

    if (rank % 2 == 0) {
        if (OSMP_Send(&message, 1, OSMP_INT, rank + 1) != OSMP_SUCCESS) {
            perror("OSMP_Send failed");
            return OSMP_FAILURE;
        }
        printf("Process %02d sent %02d to %02d\n", rank, message, rank + 1);
    } else {
        int *recvBuffer = malloc(sizeof(int));
        OSMP_Request request;
        request = NULL;
        if (OSMP_CreateRequest(&request) != OSMP_SUCCESS) {
            perror("OSMP_CreateRequest failed");
            return OSMP_FAILURE;
        }
        if (OSMP_IRecv(recvBuffer, 1, OSMP_INT, &source, &len, request) != OSMP_SUCCESS) {
            perror("OSMP_IRecv failed");
            return OSMP_FAILURE;
        }
        int test;
        if (OSMP_Test(request, &test) != OSMP_SUCCESS) {
            perror("OSMP_Request_Test failed");
            return OSMP_FAILURE;
        }
        if (test == TRUE) {
            if (source != *recvBuffer) {
                printf("Error: Process %02d received %02d from %02d\n", rank, *recvBuffer, source);
                printf("Expected: %02d\n", source);
                return OSMP_FAILURE;
            }
            printf("Rank %2d: ISend Successful\n", rank);
        } else {
            if (OSMP_Wait(request) != OSMP_SUCCESS) {
                perror("OSMP_Wait failed");
                return OSMP_FAILURE;
            }
            if (source != *recvBuffer) {
                printf("Error: Process %02d received %02d from %02d\n", rank, *recvBuffer, source);
                printf("Expected: %02d\n", source);
                return OSMP_FAILURE;
            }
            printf("Rank %2d: ISend Successful\n", rank);
        }
        free(recvBuffer);
        OSMP_RemoveRequest(&request);
    }

    printf("Rank %2d: All Tests Successful\n", rank);

    return OSMP_Finalize();
}
