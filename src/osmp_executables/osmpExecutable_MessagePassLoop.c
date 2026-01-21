//
// Created by Schnati on 12.05.2024.
//
#include <stdio.h>
#include "../osmp_library/osmplib.h"
/**
 * @brief This executable sends a message to rank 1, which is then passed around the ring multiple times
 * @param argc int number of arguments
 * @param argv char** arguments. argv[1] the amount of loops. Default is 2
 * @return
 */
int main(int argc, char *argv[]) {
    int len, size, rank, source, loops;
    if (argc < 2) {
        loops = 2;
    } else {
        loops = atoi(argv[1]);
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

    char message[40];
    sprintf(message, "Hello everyone, from %d!", rank);
    size_t messageLen = strlen(message) + 1;
    char *recvMessage = calloc(messageLen, sizeof(char));
    OSMP_Log("SendToNeighbor: calloc for recvMessage\n", 2);
    // rank 0 sends a message to rank 1. that message is then passed around the ring multiple times
    if (rank == 0) {
        if (OSMP_Send(message, (int)messageLen, OSMP_BYTE, 1) != OSMP_SUCCESS){
            perror("OSMP_Send failed");
            OSMP_Log("Failure: OSMP_Send failed\n", 3);
            return OSMP_FAILURE;
        }
        printf("Rank %d sent %02d bytes to %02d: %s\n", rank, (int)messageLen, 1, message);

        if (OSMP_Recv(recvMessage, (int)messageLen, OSMP_BYTE, &source, &len) != OSMP_SUCCESS){
            perror("OSMP_Recv failed");
            OSMP_Log("Failure: OSMP_Recv failed\n", 3);
            return OSMP_FAILURE;
        }
        printf("Rank process %02d received %02d bytes from %02d: %s\n", rank, len, source, recvMessage);

        for (int i = 0; i < loops - 1; i++) {
            if (OSMP_Send(recvMessage, len, OSMP_BYTE, 1) != OSMP_SUCCESS){
                perror("OSMP_Send failed");
                OSMP_Log("Failure: OSMP_Send failed\n", 3);
                return OSMP_FAILURE;
            }
            printf("Rank %02d sent %02d bytes to %02d: %s\n", rank, (int)messageLen, 1, message);

            if (OSMP_Recv(recvMessage, (int)messageLen, OSMP_BYTE, &source, &len) != OSMP_SUCCESS){
                perror("OSMP_Recv failed");
                OSMP_Log("Failure: OSMP_Recv failed\n", 3);
                return OSMP_FAILURE;
            }
            printf("Rank process %02d received %02d bytes from %02d: %s\n", rank, len, source, recvMessage);
        }
    } else {
        for (int i = 0; i < loops; i++) {
            printf("Rank %d waiting for message\n", rank);
            if (OSMP_Recv(recvMessage, (int)messageLen, OSMP_BYTE, &source, &len) != OSMP_SUCCESS){
                perror("OSMP_Recv failed");
                OSMP_Log("Failure: OSMP_Recv failed\n", 3);
                return OSMP_FAILURE;
            }
            printf("Rank process %02d received %02d bytes from %02d: %s\n", rank, len, source, recvMessage);

            if (OSMP_Send(recvMessage, len, OSMP_BYTE, (rank + 1) % size) != OSMP_SUCCESS){
                perror("OSMP_Send failed");
                OSMP_Log("Failure: OSMP_Send failed\n", 3);
                return OSMP_FAILURE;
            }
            printf("Rank %02d sent %02d bytes to %02d: %s\n", rank, (int)messageLen, rank +1, recvMessage);
        }

    }


    free(recvMessage);
    OSMP_Log("SendToNeighbor: free for recvMessage\n", 2);

    return OSMP_Finalize();
}
