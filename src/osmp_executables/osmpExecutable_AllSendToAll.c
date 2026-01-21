//
// Created by Schnati on 23.05.2024.
//
#include <stdio.h>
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
        OSMP_Log("Failure: OSMP_Size failed\n", 3);
        return OSMP_FAILURE;
    }
    if (OSMP_Rank(&rank) != OSMP_SUCCESS) {
        perror("OSMP_Rank failed");
        OSMP_Log("Failure: OSMP_Rank failed\n", 3);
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
                printf("Process %02d received %02d from %02d\n", rank, recvMessage, source);
            }
        }
    }

    for (int i = 0; i < size; i++) {
        if (i != rank) {
            if (messagesReceived[i] != numMessages) {
                printf("Error: Process %02d received %d messages from %02d\n", rank, messagesReceived[i], i);
                printf("Expected: %d\n", numMessages);
                return OSMP_FAILURE;
            }
        }
    }
    int rv = OSMP_Finalize();
//    printf("Process %02d finished\n", rank);
    return rv;
}

