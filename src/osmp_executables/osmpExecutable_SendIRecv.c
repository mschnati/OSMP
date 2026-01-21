/******************************************************************************
* FILE: osmpExecutable_SendIRecv.c
* DESCRIPTION:
* OSMP program with a simple pair of OSMP_Send/OSMP_Irecv calls
*
* LAST MODIFICATION: Darius Malysiak, March 21, 2023
******************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../osmp_library/osmplib.h"

int main(int argc, char *argv[])
{
    int rv, size, rank, source, len, SIZE = 100;
    char *bufin, *bufout, *bufin2, *bufout2;
    OSMP_Request myrequest = NULL, request2 = NULL;
    rv = OSMP_Init( &argc, &argv );
    rv = OSMP_Size( &size );
    rv = OSMP_Rank( &rank );
    if( size != 2 ){ 
        printf("This test requires exactly 2 processes\n");
        rv = OSMP_Finalize();
        return rv;
    }
    if( rank == 0 ) { 
        // OSMP process 0
        bufin = malloc((size_t) SIZE); // check for != NULL
        bufin2 = malloc((size_t) SIZE); // check for != NULL
        len = 10; // length
        memcpy(bufin, "Message 1", (size_t) len);
        memcpy(bufin2, "Message 2", (size_t) len);
        rv = OSMP_Send( bufin, len, OSMP_BYTE, 1 );
        rv = OSMP_Send(bufin2, len, OSMP_BYTE, 1);
        free(bufin);
        free(bufin2);
    }
    else {
        // OSMP process 1
        bufout = malloc((size_t) SIZE); // check for != NULL
        if (bufout == NULL) {
            printf("Error: malloc failed\n");
            return OSMP_FAILURE;
        }
        bufout2 = malloc((size_t) SIZE);
        if (bufout2 == NULL) {
            printf("Error: malloc failed\n");
            return OSMP_FAILURE;
        }
        rv = OSMP_CreateRequest( &myrequest );
        rv = OSMP_CreateRequest(&request2);
        rv = OSMP_IRecv( bufout, SIZE, OSMP_BYTE, &source, &len, myrequest );
        if (myrequest == NULL) {
            printf("Error: OSMP_IRecv myrequest failed\n");
            return OSMP_FAILURE;
        }
        rv = OSMP_IRecv(bufout2, SIZE, OSMP_BYTE, &source, &len, request2);
        if (request2 == NULL) {
            printf("Error: OSMP_IRecv request2 failed\n");
            return OSMP_FAILURE;
        }
        // do something important…
        // check if operation is completed and wait if not
        rv = OSMP_Wait( myrequest );
        rv = OSMP_Wait(request2);
        // OSMP_IRecv() completed, use bufout

        printf("%s\n", bufout);
        printf("%s\n", bufout2);
        fflush(stdout);
        rv = OSMP_RemoveRequest(&myrequest);
        rv = OSMP_RemoveRequest(&request2);
        free(bufout);
        free(bufout2);
        if( rv != OSMP_SUCCESS ){
            printf("Error: OSMP_RemoveRequest failed\n");
        }
    }
    rv = OSMP_Finalize();
    if (rv != OSMP_SUCCESS) {
        printf("Error: OSMP_Finalize failed\n");
    }
    return rv;
}
