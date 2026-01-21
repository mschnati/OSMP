//
// Created by Schnati on 12.05.2024.
//
#include <stdio.h>
#include "../osmp_library/osmplib.h"

/**
 * @brief This program sends a message to its right neighbor if its rank is even, otherwise it receives a message from its left neighbor
 *        argv[1] of osmp_run, the amount of processes, must be even
 * @param argc The number of arguments
 * @param argv The arguments
 * @return int OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char *argv[]) {
    int len, size, rank, source;

    if (OSMP_Init(&argc, &argv) != OSMP_SUCCESS){
        perror("OSMP_Init failed");
        return OSMP_FAILURE;
    }

    if (OSMP_Size(&size) != OSMP_SUCCESS){
        perror("OSMP_Size failed");
        OSMP_Log("Failure: OSMP_Size failed\n", 3);
        return OSMP_FAILURE;
    }

    if (size % 2 != 0){
        perror("This program requires an even number of processes");
        OSMP_Log("Failure: SendToNeighbor requires an even number of processes\n", 3);
        return OSMP_FAILURE;
    }

    if (OSMP_Rank(&rank) != OSMP_SUCCESS){
        perror("OSMP_Rank failed");
        OSMP_Log("Failure: OSMP_Rank failed\n", 3);
        return OSMP_FAILURE;
    }

    char message[60];
    sprintf(message, "Hello from %d, to Neighbor %d", rank, (rank + 1) % size);
    size_t messageLen = strlen(message) + 1;
    char *recvMessage = calloc(messageLen, sizeof(char));
    OSMP_Log("SendToNeighbor: calloc for recvMessage\n", 2);
    // even processes send to their right neighbor
    if (rank % 2 == 0){
        if (OSMP_Send(message, (int)messageLen, OSMP_BYTE, (rank + 1) % size) != OSMP_SUCCESS){
            perror("OSMP_Send failed");
            OSMP_Log("Failure: OSMP_Send failed\n", 3);
            return OSMP_FAILURE;
        }
        printf("Rank %02d sent %02d bytes to %02d: %s\n", rank, (int)messageLen, (rank + 1) % size, message);
    } else {
        if (OSMP_Recv(recvMessage, (int)messageLen, OSMP_BYTE, &source, &len) != OSMP_SUCCESS){
            perror("OSMP_Recv failed");
            OSMP_Log("Failure: OSMP_Recv failed\n", 3);
            return OSMP_FAILURE;
        }
        printf("Rank process %02d received %02d bytes from %02d: %s\n", rank, len, source, recvMessage);
    }

    free(recvMessage);
    OSMP_Log("SendToNeighbor: free for recvMessage\n", 2);
    if (OSMP_Finalize() != OSMP_SUCCESS){
        perror("OSMP_Finalize failed");
        OSMP_Log("Failure: OSMP_Finalize failed\n", 3);
        return OSMP_FAILURE;
    }

    return OSMP_SUCCESS;
}
