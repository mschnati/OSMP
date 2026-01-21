#ifndef OSMP_RUN_H
#define OSMP_RUN_H

#define _GNU_SOURCE

#include <stdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <string.h>
#include <dirent.h>

/**
 * @brief Converts a string to an integer and checks if the number is within the given range
 *
 * @param str [in] The string to be converted
 * @param num [out] The integer to store the result
 * @param max [in] The maximum allowed value for the integer
 * @return int OSMP_SUCCESS if the conversion was successful and the number is within the bounds, OSMP_FAILURE otherwise
 */
int StrToIntMaxValue(char *str, int *num, int max);

/**
 * @brief Checks the command line arguments for the number of processes, the log file, the logVerbosity level, the executable and its arguments
 * @param argc [in] The number of arguments
 * @param argv [in] The arguments
 * @param numProcesses [out] The number of processes to be started
 * @param executable [out] The name of the executable to be started
 * @param execArgs [out] The arguments for the executable
 * @param numExecArgs [out] The number of arguments for the executable
 * @param logVerbosity [out] The verbosity level for the log file
 * @param logFileFD [out] The file descriptor for the log file
 * @param logFilePath [out] The path to the log file
 * @return OSMP_SUCCESS if the arguments are valid, OSMP_FAILURE otherwise
 */
int CheckArguments(int argc, char **argv, int *numProcesses, char **executable, char ***execArgs, int *numExecArgs, int *logVerbosity, FILE **logFileFD, char **logFilePath);

/**
 * @brief Logs a message to the log file, if the logging level is high enough
 * @param [in] message The message to be logged
 * @param [in] level The logging level of the message
 * @param [in] logVerbosity The verbosity chosen for the log file
 * @param [in] logFile The file to log to
 * @return int OSMP_SUCCESS if the message was logged successfully, OSMP_FAILURE if the logging level is too low
 */
int LogRunner(const char *message, int level, int logVerbosity, FILE *logFile);

/**
 * @brief Creates the shared memory name for the parent
 * @param name [out] The name of the shared memory
 * @return int OSMP_SUCCESS if the name was created successfully, OSMP_FAILURE otherwise
 */
int ParentShmName(char **name);

/**
 * @brief Deletes all files with a given prefix in a directory
 * @param directory [in] Directory to search for files
 * @param prefix [in] Prefix of the files to be deleted
 */
void DeleteFilesWithPrefix(const char *directory, const char *prefix);
#endif // OSMP_RUN_H
