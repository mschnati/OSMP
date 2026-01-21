cmake_minimum_required(VERSION 3.16.3)  # CMake version check
project(OSMP) # Create project "OSMP"
set(CMAKE_C_STANDARD 99)

#== ASAN ==#
 add_compile_options(-fsanitize=address)
 add_link_options(-fsanitize=address)

#== Compiler Flags ==#
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -pedantic -Wall -Werror -Wextra -Wconversion -g")

#== ADD Source files to Variable for executables ==#
set(SOURCES_FOR_STARTER
    src/osmp_runner/osmp_run.c src/osmp_runner/osmp_run.h
)
set(MAIN_SOURCES_FOR_EXECUTABLES
    src/osmp_library/OSMP.h
)
set(LIBRARY_SRC_FILES
    src/osmp_library/osmplib.c src/osmp_library/osmplib.h
    src/osmp_library/OSMP.h
)

#== set sources for each executable ==#
#== If you want to add a new executable, copy one of the following blocks and modify it ==#
set(SOURCES_FOR_EXECUTABLE_EXAMPLE_SENDIRECV
    src/osmp_executables/osmpExecutable_SendIRecv.c
    ${MAIN_SOURCES_FOR_EXECUTABLES}
)
set(SOURCES_FOR_EXECUTABLE_EXAMPLE_SENDRECV
    src/osmp_executables/osmpExecutable_SendRecv.c
    ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#echoall
set(SOURCES_FOR_EXECUTABLE_ECHOALL
        src/osmp_executables/osmpExecutable_echoall.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#SendToNeighbor
set(SOURCES_FOR_EXECUTABLE_SENDTONEIGHBOR
        src/osmp_executables/osmpExecutable_SendToNeighbor.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#MessagePassLoop
set(SOURCES_FOR_EXECUTABLE_MESSAGEPASSLOOP
        src/osmp_executables/osmpExecutable_MessagePassLoop.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#AllSendToSame
set(SOURCES_FOR_EXECUTABLE_ALLSENDTOSAME
        src/osmp_executables/osmpExecutable_AllSendToSame.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#Gatherer
set(SOURCES_FOR_EXECUTABLE_GATHERER
        src/osmp_executables/osmpExecutable_Gatherer.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#AllSendToAll
set(SOURCES_FOR_EXECUTABLE_ALLSENDTOALL
        src/osmp_executables/osmpExecutable_AllSendToAll.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#Datatypes
set(SOURCES_FOR_EXECUTABLE_DATATYPES
        src/osmp_executables/osmpExecutable_Datatypes.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#IAllSendToAll
set(SOURCES_FOR_EXECUTABLE_ISENDALLTOALL
        src/osmp_executables/osmpExecutable_ISendAllToAll.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#IRecvAllToAll
set(SOURCES_FOR_EXECUTABLE_IRECVALLTOALL
        src/osmp_executables/osmpExecutable_IRecvAllToAll.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)
#Everything
set(SOURCES_FOR_EXECUTABLE_EVERYTHING
        src/osmp_executables/osmpExecutable_Everything.c
        ${MAIN_SOURCES_FOR_EXECUTABLES}
)

#== Add executable target with source files listed in SOURCE_FILES variable ==#
#== If you added a new executable, add a new add_executable line here ==#
add_executable(osmp_run ${SOURCES_FOR_STARTER})
add_executable(osmpExecutable_SendIRecv ${SOURCES_FOR_EXECUTABLE_EXAMPLE_SENDIRECV} )
add_executable(osmpExecutable_SendRecv ${SOURCES_FOR_EXECUTABLE_EXAMPLE_SENDRECV} )
add_executable(osmpExecutable_echoall ${SOURCES_FOR_EXECUTABLE_ECHOALL} )
add_executable(osmpExecutable_SendToNeighbor ${SOURCES_FOR_EXECUTABLE_SENDTONEIGHBOR} )
add_executable(osmpExecutable_MessagePassLoop ${SOURCES_FOR_EXECUTABLE_MESSAGEPASSLOOP} )
add_executable(osmpExecutable_AllSendToSame ${SOURCES_FOR_EXECUTABLE_ALLSENDTOSAME} )
add_executable(osmpExecutable_Gatherer ${SOURCES_FOR_EXECUTABLE_GATHERER} )
add_executable(osmpExecutable_AllSendToAll ${SOURCES_FOR_EXECUTABLE_ALLSENDTOALL})
add_executable(osmpExecutable_Datatypes ${SOURCES_FOR_EXECUTABLE_DATATYPES})
add_executable(osmpExecutable_ISendAllToAll ${SOURCES_FOR_EXECUTABLE_ISENDALLTOALL})
add_executable(osmpExecutable_IRecvAllToAll ${SOURCES_FOR_EXECUTABLE_IRECVALLTOALL})
add_executable(osmpExecutable_Everything ${SOURCES_FOR_EXECUTABLE_EVERYTHING})

#== Add Library taget ==#
add_library(libosmp STATIC ${LIBRARY_SRC_FILES})

#== Link Library to executables ==#
#== If you added a new executable, add a new target_link_libraries line here ==#
set(LIBRARIES
        pthread
        libosmp
        rt)

target_link_libraries(osmp_run ${LIBRARIES})
target_link_libraries(osmpExecutable_SendIRecv ${LIBRARIES})
target_link_libraries(osmpExecutable_SendRecv ${LIBRARIES})
target_link_libraries(osmpExecutable_echoall ${LIBRARIES})
target_link_libraries(osmpExecutable_SendToNeighbor ${LIBRARIES})
target_link_libraries(osmpExecutable_MessagePassLoop ${LIBRARIES})
target_link_libraries(osmpExecutable_AllSendToSame ${LIBRARIES})
target_link_libraries(osmpExecutable_Gatherer ${LIBRARIES})
target_link_libraries(osmpExecutable_AllSendToAll ${LIBRARIES})
target_link_libraries(osmpExecutable_Datatypes ${LIBRARIES})
target_link_libraries(osmpExecutable_ISendAllToAll ${LIBRARIES})
target_link_libraries(osmpExecutable_IRecvAllToAll ${LIBRARIES})
target_link_libraries(osmpExecutable_Everything ${LIBRARIES})
