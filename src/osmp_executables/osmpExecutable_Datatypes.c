//
// Created by Schnati on 23.05.2024.
//
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../osmp_library/osmplib.h"
int send_receive_data(int rank);
/**
 * @brief This executable tests the different datatypes of the OSMP library
 * @param argc The number of arguments
 * @param argv The arguments
 * @return int OSMP_SUCCESS if the program ran successfully, OSMP_FAILURE otherwise
 */
int main(int argc, char **argv) {
    int rv, size, rank;
    rv = OSMP_Init(&argc, &argv);
    if (rv == -1) {
        printf("Initialization failed at Line: %d Func: %s\n", __LINE__, __func__);
        return OSMP_FAILURE;
    }
    rv = OSMP_Size(&size);
    if (rv == -1) {
        printf("Failed to get size at Line: %d Func: %s\n", __LINE__, __func__);
        return OSMP_FAILURE;
    }
    rv = OSMP_Rank(&rank);
    if (rv == -1) {
        printf("Failed to get rank at Line: %d Func: %s\n", __LINE__, __func__);
        return OSMP_FAILURE;
    }
    if (size != 2) {
        printf("This test requires exactly 2 processes.\n");
        return OSMP_FAILURE;
    }

    send_receive_data(rank);

    return OSMP_Finalize();
}

int send_receive_data(int rank) {
    // Define the data to be sent for each datatype
    short bufinSHORT[1] = {2};
    int bufinINT[2] = {1, 1337};
    long bufinLONG[1] = {3};
    unsigned char bufinUNSIGNEDCHAR[1] = {5};
    unsigned bufinUNSIGNED[1] = {7};
    unsigned short bufinUNSIGNEDSHORT[1] = {6};
    unsigned long bufinUNSIGNEDLONG[1] = {4};
    float bufinFLOAT[1] = {8.8888f};
    double bufinDOUBLE[1] = {9.9999};
    char bufinBYTE[] = "Chars as bytes";

    if (rank == 0) {  // Sender
        if (OSMP_Send(bufinSHORT, 1, OSMP_SHORT, 1) != OSMP_SUCCESS) {
            printf("Failed to send SHORT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinINT, 2, OSMP_INT, 1) != OSMP_SUCCESS) {
            printf("Failed to send INT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinLONG, 1, OSMP_LONG, 1) != OSMP_SUCCESS) {
            printf("Failed to send LONG at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinUNSIGNEDCHAR, 1, OSMP_UNSIGNED_CHAR, 1) != OSMP_SUCCESS) {
            printf("Failed to send UNSIGNED_CHAR at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinUNSIGNED, 1, OSMP_UNSIGNED, 1) != OSMP_SUCCESS) {
            printf("Failed to send UNSIGNED at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinUNSIGNEDSHORT, 1, OSMP_UNSIGNED_SHORT, 1) != OSMP_SUCCESS) {
            printf("Failed to send UNSIGNED_SHORT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinUNSIGNEDLONG, 1, OSMP_UNSIGNED_LONG, 1) != OSMP_SUCCESS) {
            printf("Failed to send UNSIGNED_LONG at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinFLOAT, 1, OSMP_FLOAT, 1) != OSMP_SUCCESS) {
            printf("Failed to send FLOAT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinDOUBLE, 1, OSMP_DOUBLE, 1) != OSMP_SUCCESS) {
            printf("Failed to send DOUBLE at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        if (OSMP_Send(bufinBYTE, (int)strlen(bufinBYTE) + 1, OSMP_BYTE, 1) != OSMP_SUCCESS) {
            printf("Failed to send BYTE at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
    } else {  // Receiver
        int source, len;
        short bufoutSHORT[1];
        int bufoutINT[2];
        long bufoutLONG[1];
        unsigned char bufoutUNSIGNEDCHAR[1];
        unsigned bufoutUNSIGNED[1];
        unsigned short bufoutUNSIGNEDSHORT[1];
        unsigned long bufoutUNSIGNEDLONG[1];
        float bufoutFLOAT[1];
        double bufoutDOUBLE[1];
        char bufoutBYTE[20];

        sleep(1);  // Ensure order of messages

        if (OSMP_Recv(bufoutSHORT, 1, OSMP_SHORT, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive SHORT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("SHORT: OSMP process %d received %d bytes from %d [%d]\n", rank, len, source, bufoutSHORT[0]);

        if (OSMP_Recv(bufoutINT, 2, OSMP_INT, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive INT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("INT: OSMP process %d received %d bytes from %d [%d, %d]\n", rank, len, source, bufoutINT[0], bufoutINT[1]);

        if (OSMP_Recv(bufoutLONG, 1, OSMP_LONG, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive LONG at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("LONG: OSMP process %d received %d bytes from %d [%ld]\n", rank, len, source, bufoutLONG[0]);

        if (OSMP_Recv(bufoutUNSIGNEDCHAR, 1, OSMP_UNSIGNED_CHAR, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive UNSIGNED_CHAR at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("UNSIGNED_CHAR: OSMP process %d received %d bytes from %d [%d]\n", rank, len, source, bufoutUNSIGNEDCHAR[0]);

        if (OSMP_Recv(bufoutUNSIGNED, 1, OSMP_UNSIGNED, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive UNSIGNED at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("UNSIGNED: OSMP process %d received %d bytes from %d [%d]\n", rank, len, source, bufoutUNSIGNED[0]);

        if (OSMP_Recv(bufoutUNSIGNEDSHORT, 1, OSMP_UNSIGNED_SHORT, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive UNSIGNED_SHORT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("UNSIGNED_SHORT: OSMP process %d received %d bytes from %d [%d]\n", rank, len, source, bufoutUNSIGNEDSHORT[0]);

        if (OSMP_Recv(bufoutUNSIGNEDLONG, 1, OSMP_UNSIGNED_LONG, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive UNSIGNED_LONG at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }

        if (OSMP_Recv(bufoutFLOAT, 1, OSMP_FLOAT, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive FLOAT at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("FLOAT: OSMP process %d received %d bytes from %d [%f]\n", rank, len, source, bufoutFLOAT[0]);

        if (OSMP_Recv(bufoutDOUBLE, 1, OSMP_DOUBLE, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive DOUBLE at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("DOUBLE: OSMP process %d received %d bytes from %d [%f]\n", rank, len, source, bufoutDOUBLE[0]);

        if (OSMP_Recv(bufoutBYTE, (int)strlen(bufinBYTE) + 1, OSMP_BYTE, &source, &len) != OSMP_SUCCESS) {
            printf("Failed to receive BYTE at Line: %d Func: %s\n", __LINE__, __func__);
            return OSMP_FAILURE;
        }
        printf("BYTE: OSMP process %d received %d bytes from %d [%s]\n", rank, len, source, bufoutBYTE);
    }
    return OSMP_SUCCESS;
}

