/******************************************************************************
* FILE: osmpExecutable_SendRecv.c
* DESCRIPTION:
* OSMP program with a simple pair of blocking OSMP_Send/OSMP_Recv calls
*
* LAST MODIFICATION: Darius Malysiak, March 21, 2023
******************************************************************************/
#include <stdio.h>

#include "../osmp_library/osmplib.h"

int main(int argc, char *argv[]) {
    int rv, size, rank, source;
    int bufin[2], bufout[2], len;
    rv = OSMP_Init(&argc, &argv);
    rv = OSMP_Size(&size);
    rv = OSMP_Rank(&rank);
    if (size != 2) {
        /* Fehlerbehandlung */
    }
    if (rank == 0) { 
        // OSMP process 0
        bufin[0] = 4242;
        bufin[1] = 1337;
        rv = OSMP_Send(bufin, 2, OSMP_INT, 1);
    } else { 
        // OSMP process 1
        rv = OSMP_Recv(bufout, 2, OSMP_INT, &source, &len);
        printf("OSMP process %d received %d byte from %d [%d:%d] \n", rank, len, source, bufout[0], bufout[1]);
    }
    rv = OSMP_Finalize();
    printf("%d\n", rv);
    printf("OSMP process %d finished\n", rank);
    return 0;
}
