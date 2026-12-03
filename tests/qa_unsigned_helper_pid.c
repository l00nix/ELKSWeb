/* Execute the production decoder caller with ELKS-width process results. */
#include <stdint.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>

static pid_t real_pid;
static unsigned process_fault, waits;
void qa_helper_process_fault(unsigned fault) { process_fault = fault; waits = 0; }
unsigned qa_helper_waits(void) { return waits; }

static uint16_t qa_fork(void)
{
    if (process_fault == 1) {
        errno = EAGAIN;
        return UINT16_MAX;
    }
    real_pid = fork();
    return real_pid < 0 ? UINT16_MAX : real_pid == 0 ? 0 : 42;
}
static uint16_t qa_waitpid(uint16_t pid, int *status, int flags)
{
    pid_t result;
    ++waits;
    if (pid != 42 || real_pid <= 0) {
        errno = ECHILD;
        return UINT16_MAX;
    }
    if (process_fault == 2 && waits == 1) {
        errno = EINTR;
        return UINT16_MAX;
    }
    result = waitpid(real_pid, status, flags);
    return result == real_pid ? 42 : UINT16_MAX;
}
#define pid_t uint16_t
#define fork qa_fork
#define waitpid qa_waitpid
#include "../src/images.c"
