//
// Created by schnati on 27.05.24.
//
#include "../osmp_library/osmplib.h"

/**
 * @brief This executable makes all processes send a message to all other processes
          MAXIMUM PROCESS COUNT: 256 <- This is a limitation of the OSMP library (OSMP_MAX_SLOTS)
 * @param argc The number of arguments
 * @param argv The arguments. argv[1] the number of messages to send (default 1)
 * @return int OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char *argv[]) {
    int len, size, rank, source, numMessages = 1;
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
    int messagesReceived[size];

    int message = rank;
    int recvMessage = 0;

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
            printf("Process %2d received %2d from %2d\n", rank, recvMessage, source);

            OSMP_RemoveRequest(&requests[j]);
        }
    }

    for (int i = 0; i < size; i++) {
        if (i == rank) {
            continue;
        }
        if (messagesReceived[i] != numMessages) {
            printf("Error: Process %02d received %d messages from %02d\n", rank, messagesReceived[i], i);
            printf("Expected: %d\n", numMessages);
            return OSMP_FAILURE;
        }
//        OSMP_Wait(requests[i]);
//        OSMP_RemoveRequest(&requests[i]);
    }

    printf("Rank %d finished\n", rank);
    return OSMP_Finalize();
}
