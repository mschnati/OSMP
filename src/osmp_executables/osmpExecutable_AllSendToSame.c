//
// Created by Schnati on 15.05.2024.
//
#include <stdio.h>
#include "../osmp_library/osmplib.h"

/**
 * @brief This executable makes all processes send a message to the same process
 * @param argc The number of arguments
 * @param argv The arguments. argv[1] the process to send to (default 0),
 *                      argv[2] the number of messages to send (default 1)
 * @return int OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char *argv[]) {
    int len, size, rank, source, processToMessage = 0, numMessages = 1;
    if (argc >= 2) {
        processToMessage = atoi(argv[1]);
        if (argc >= 3) {
            numMessages = atoi(argv[2]);
        }
    }

    if (OSMP_Init(&argc, &argv) != OSMP_SUCCESS){
        perror("OSMP_Init failed");
        return OSMP_FAILURE;
    }
    if (OSMP_Size(&size) != OSMP_SUCCESS){
        perror("OSMP_Size failed");
        OSMP_Log("Failure: OSMP_Size failed\n", 3);
        return OSMP_FAILURE;
    }
    if (OSMP_Rank(&rank) != OSMP_SUCCESS){
        perror("OSMP_Rank failed");
        OSMP_Log("Failure: OSMP_Rank failed\n", 3);
        return OSMP_FAILURE;
    }

    int receivedMessageFrom[size];
    for (int i = 0; i < size; i++) {
        receivedMessageFrom[i] = 0;
    }

    char message[20];
    sprintf(message, "Hello from %d", rank);
    size_t messageLen = strlen(message) + 2;
    char *recvMessage = calloc(messageLen, sizeof(char));
    recvMessage[messageLen-1] = '\0';
    OSMP_Log("SendToNeighbor: calloc for recvMessage\n", 2);
    // processToMessage receives a message from all other processes
    if (rank == processToMessage) {
        for (int i = 0; i < size * numMessages - numMessages; i++) {
            if (OSMP_Recv(recvMessage, (int)messageLen, OSMP_BYTE, &source, &len) != OSMP_SUCCESS){
                perror("OSMP_Recv failed");
                OSMP_Log("Failure: OSMP_Recv failed\n", 3);
                free(recvMessage);
                return OSMP_FAILURE;
            }
            recvMessage[messageLen-1] = '\0';
            printf("Process %02d received %02d bytes from %02d: %s\n", rank, len, source, recvMessage);
            receivedMessageFrom[source]++;
        }
    } else {
        for (int i = 0; i < numMessages; i++) {
            if (OSMP_Send(message, (int)messageLen, OSMP_BYTE, processToMessage) != OSMP_SUCCESS){
                perror("OSMP_Send failed");
                OSMP_Log("Failure: OSMP_Send failed\n", 3);
                free(recvMessage);
                return OSMP_FAILURE;
            }
            printf("Process %02d sent %02d bytes to %02d: %s\n", rank, (int)messageLen, processToMessage, message);
        }
    }

    if (rank == processToMessage) {
        for (int i = 0; i < size; i++) {
            if (i == processToMessage) {
                continue;
            }
            if (receivedMessageFrom[i] != numMessages) {
                printf("Failure: Only received %02d messages from process %02d\n", receivedMessageFrom[i], i);
                free(recvMessage);
                return OSMP_FAILURE;
            }
        }
    }

    free(recvMessage);
    OSMP_Log("SendToNeighbor: free(recvMessage)\n", 2);
    return OSMP_Finalize();
}
