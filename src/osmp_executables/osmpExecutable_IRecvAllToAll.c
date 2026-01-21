//
// Created by Schnati on 18.06.2024.
//
#include "../osmp_library/osmplib.h"
/**
 * @brief This executable makes all processes send a message to all other processes and Reveive with IRecv
 * @param argc The number of arguments
 * @param argv The arguments. argv[1] the number of messages to send (default 1)
 * @return int OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char *argv[]) {
    int size, rank, len, numMessages = 1;
    int requestFinished;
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

    int messagesReceived[size], sources[size];
    int *recvMessages = malloc((size_t)size * sizeof(int));
    int message = rank;
    OSMP_RequestQueue pendingRequests;
    OSMP_RequestQueue_Init(&pendingRequests);
    OSMP_RequestNode *current;
    OSMP_RequestNode *next;

    OSMP_Request requests[size];
    for (int i = 0; i < size; i++) {
        messagesReceived[i] = 0;
        requests[i] = NULL;
        if (i == rank) {
            continue;
        }
        OSMP_CreateRequest(&requests[i]);
    }

    for (int i = 0; i < numMessages; i++) {
        for (int j = 0; j < size; j++) {
            if (j == rank) {
                continue;
            }
            if (OSMP_IRecv(&recvMessages[j], 1, OSMP_INT, &sources[j], &len, requests[j]) != OSMP_SUCCESS) {
                perror("OSMP_Recv failed");
                free(recvMessages);
                return OSMP_FAILURE;
            }
            if (OSMP_RequestQueue_Push(&pendingRequests, requests[j]) != OSMP_SUCCESS) {
                perror("OSMP_RequestQueue_Push failed");
                free(recvMessages);
                return OSMP_FAILURE;
            }
            if (OSMP_Send(&message, 1, OSMP_INT, j) != OSMP_SUCCESS) {
                perror("OSMP_Send failed");
                free(recvMessages);
                return OSMP_FAILURE;
            }

            current = pendingRequests.head;
            while (current != NULL) {
                if (OSMP_Test(current->request, &requestFinished) != OSMP_SUCCESS) {
                    perror("OSMP_Request_Test failed");
                    free(recvMessages);
                    return OSMP_FAILURE;
                }
                next = current->next;
                if (requestFinished == TRUE) {
                    OSMP_Wait(current->request);
                    printf("Process %02d received %02d from %02d\n", rank, *((int*)current->request->buffer), *current->request->source);
                    messagesReceived[*current->request->source]++;
                    OSMP_Request_t *removeRequest;
                    OSMP_RequestQueue_Pop(&pendingRequests, &removeRequest, current->request->thread);
                    OSMP_RemoveRequest((OSMP_Request) &removeRequest);
                }
                current = next;
            }
        }
    }
    printf("Process %02d finished sending\n", rank);
    while (pendingRequests.head != NULL) {
        if (OSMP_Wait(pendingRequests.head->request) != OSMP_SUCCESS) {
            perror("OSMP_Request_Wait failed");
            free(recvMessages);
            return OSMP_FAILURE;
        }
        printf("Process %02d received %02d from %02d\n", rank, *((int*)pendingRequests.head->request->buffer), *pendingRequests.head->request->source);
        messagesReceived[*pendingRequests.head->request->source]++;
        OSMP_Request_t *removeRequest;
        OSMP_RequestQueue_Pop(&pendingRequests, &removeRequest, FALSE);
        OSMP_RemoveRequest((OSMP_Request) &removeRequest);
    }

    for (int i = 0; i < size; i++) {
        if (i == rank) {
            continue;
        }
        if (messagesReceived[i] != numMessages) {
            printf("Error: Process %02d received %d messages from %02d\n", rank, messagesReceived[i], i);
            printf("Expected: %d\n", numMessages);
            free(recvMessages);
            return OSMP_FAILURE;
        }
    }
    printf("Process %02d received %d messages from all processes\n", rank, numMessages);
    free(recvMessages);

    return OSMP_Finalize();
}
