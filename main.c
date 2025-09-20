#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

#define MAX_LINE 1024
#define MAX_ARGS 100

// Function to split string into tokens
void parse(char *line, char **args) {
    int i = 0;
    args[i] = strtok(line, " \t");
    while (args[i] != NULL) {
        i++;
        args[i] = strtok(NULL, " \t");
    }
}

// Execute single command (no pipe)
void execute_command(char **args, int background) {
    pid_t pid = fork();

    if (pid == 0) {
        // Handle redirection
        for (int i = 0; args[i] != NULL; i++) {
            if (strcmp(args[i], ">") == 0) {
                int fd = open(args[i+1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
                dup2(fd, STDOUT_FILENO);
                close(fd);
                args[i] = NULL; // Cut off args after redirection
            }
            else if (strcmp(args[i], "<") == 0) {
                int fd = open(args[i+1], O_RDONLY);
                dup2(fd, STDIN_FILENO);
                close(fd);
                args[i] = NULL;
            }
        }

        execvp(args[0], args);
        perror("exec failed");
        exit(1);
    } 
    else {
        if (!background) {
            waitpid(pid, NULL, 0); // wait only if not background
        }
    }
}

// Handle piping
void execute_pipe(char *cmd1, char *cmd2) {
    char *args1[MAX_ARGS], *args2[MAX_ARGS];
    parse(cmd1, args1);
    parse(cmd2, args2);

    int fd[2];
    pipe(fd);

    pid_t pid1 = fork();
    if (pid1 == 0) {
        dup2(fd[1], STDOUT_FILENO); // write end
        close(fd[0]);
        close(fd[1]);
        execvp(args1[0], args1);
        perror("exec failed");
        exit(1);
    }

    pid_t pid2 = fork();
    if (pid2 == 0) {
        dup2(fd[0], STDIN_FILENO); // read end
        close(fd[0]);
        close(fd[1]);
        execvp(args2[0], args2);
        perror("exec failed");
        exit(1);
    }

    close(fd[0]);
    close(fd[1]);

    waitpid(pid1, NULL, 0);
    waitpid(pid2, NULL, 0);
}

int main() {
    char line[MAX_LINE];
    char *args[MAX_ARGS];

    while (1) {
        printf("myshell> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }

        line[strcspn(line, "\n")] = 0; // remove newline

        if (strlen(line) == 0) continue; // empty input

        // Built-in exit
        if (strcmp(line, "exit") == 0) break;

        // Check for pipe
        char *pipe_pos = strchr(line, '|');
        if (pipe_pos != NULL) {
            *pipe_pos = '\0';
            char *cmd1 = line;
            char *cmd2 = pipe_pos + 1;
            execute_pipe(cmd1, cmd2);
            continue;
        }

        parse(line, args);
        if (args[0] == NULL) continue;

        // Built-in cd
        if (strcmp(args[0], "cd") == 0) {
            if (args[1] == NULL) {
                fprintf(stderr, "cd: missing argument\n");
            } else {
                if (chdir(args[1]) != 0) {
                    perror("cd failed");
                }
            }
            continue;
        }

        // Background job?
        int background = 0;
        for (int i = 0; args[i] != NULL; i++) {
            if (strcmp(args[i], "&") == 0) {
                background = 1;
                args[i] = NULL;
            }
        }

        execute_command(args, background);
    }

    return 0;
}

