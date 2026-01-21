//
// Created by Schnati on 22.05.2024.
//
#include <stdio.h>
#include "../osmp_library/osmplib.h"

/**
 * @brief This executable makes one process gather data from all other processes
 * @param argc The number of arguments
 * @param argv The arguments. argv[1] the number of gathers to perform (default 1)
 * @return int OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char *argv[]) {
    OSMP_Init(&argc, &argv);
    int gatherCount = 1;
    if (argc > 1) {
        gatherCount = atoi(argv[1]);
    }

    for (int gathers = 1; gathers <= gatherCount; gathers++) {
        int size, sendarray[20], *rbuf = NULL;
        int myrank, root = 0;
        OSMP_Size(&size);
        OSMP_Rank(&myrank);
        sendarray[0] = getpid();
        sendarray[1] = myrank;
        for (int i = 2; i < 20; i++) {
            sendarray[i] = myrank + i * gathers;
        }


        if (myrank == root) {
            rbuf = (int *) malloc((size_t) size * 20 * sizeof(int));
        }

        OSMP_Gather(sendarray, 20, OSMP_INT, rbuf, 20, OSMP_INT, root);

        if (myrank == root) {
            for (int i = 0; i < size; i++) {
                printf("Gather: %d, Receiving from %d with pid %d \n", gathers, rbuf[i * 20 + 1], rbuf[i * 20]);
                for (int j = 2; j < 20; j++) {
                    printf("Gather: %d, Rank %d received %d from %d\n", gathers, root, rbuf[i * 20 + j], rbuf[i * 20 + 1]);
                    if (rbuf[i * 20 + j] != rbuf[i * 20 + 1] + j * gathers) {
                        printf("Error: Rank %d received %d from %d\n", root, rbuf[i * 20 + j], rbuf[i * 20 + 1]);
                        printf("Expected: %d\n", rbuf[i * 20 + 1] + j * gathers);
                        return OSMP_FAILURE;
                    }
                }
            }
            free(rbuf);
        }
    }
    return OSMP_Finalize();
}
