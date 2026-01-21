//
// Created by ms730638 on 11.04.24.
//
#include <stdio.h>
#include "../osmp_library/osmplib.h"
int main(int argc, char *argv[]) {
    OSMP_Init(&argc, &argv);
    for (int i = 1; i < argc; i++) {
        printf("%s\n", argv[i]);
    }
    return 0;
}
