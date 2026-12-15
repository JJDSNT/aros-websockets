/*
 * Exec-signal service wake for libwebsockets on AROS: see lws_aros_wake.h.
 */
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <exec/semaphores.h>
#include <proto/exec.h>
#include <lws_aros_wake.h>
#include <poll.h>

#define LWS_AROS_WAKE_MAX 16

struct wake {
	struct Task	*task;
	ULONG		mask;
	BYTE		bit;
	int		fd;
};

static struct wake wakes[LWS_AROS_WAKE_MAX];
static struct SignalSemaphore lock;
static int lock_ready;

static void
lock_init(void)
{
	Forbid();
	if (!lock_ready) {
		memset(&lock, 0, sizeof(lock));
		InitSemaphore(&lock);
		lock_ready = 1;
	}
	Permit();
}

int
lws_aros_wake_create(int *fd)
{
	BYTE bit;
	int s, n;

	lock_init();

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s < 0)
		return -1;

	bit = AllocSignal(-1);
	if (bit < 0) {
		CloseSocket(s);
		errno = ENOMEM;
		return -1;
	}

	ObtainSemaphore(&lock);
	for (n = 0; n < LWS_AROS_WAKE_MAX; n++)
		if (!wakes[n].task) {
			wakes[n].task = FindTask(NULL);
			wakes[n].bit = bit;
			wakes[n].mask = 1UL << bit;
			wakes[n].fd = s;
			break;
		}
	ReleaseSemaphore(&lock);

	if (n == LWS_AROS_WAKE_MAX) {
		FreeSignal(bit);
		CloseSocket(s);
		errno = ENFILE;
		return -1;
	}

	*fd = s;

	return 0;
}

int
lws_aros_wake_signal(int fd)
{
	int n, ret = -1;

	ObtainSemaphoreShared(&lock);
	for (n = 0; n < LWS_AROS_WAKE_MAX; n++)
		if (wakes[n].task && wakes[n].fd == fd) {
			Signal(wakes[n].task, wakes[n].mask);
			ret = 0;
			break;
		}
	ReleaseSemaphore(&lock);

	return ret;
}

void
lws_aros_wake_close(int fd)
{
	int n;

	if (!lock_ready)
		return;

	ObtainSemaphore(&lock);
	for (n = 0; n < LWS_AROS_WAKE_MAX; n++)
		if (wakes[n].task && wakes[n].fd == fd) {
			/* the signal belongs to the task that allocated it */
			if (wakes[n].task == FindTask(NULL))
				FreeSignal(wakes[n].bit);
			wakes[n].task = NULL;
			CloseSocket(fd);
			break;
		}
	ReleaseSemaphore(&lock);
}

/*
 * For poll(): the wake signal mask of the calling task and its stand-in
 * descriptor, or 0 if the task services no lws context.
 */
ULONG
lws_aros_wake_mask(int *fd)
{
	struct Task *me = FindTask(NULL);
	ULONG mask = 0;
	int n;

	if (!lock_ready)
		return 0;

	ObtainSemaphoreShared(&lock);
	for (n = 0; n < LWS_AROS_WAKE_MAX; n++)
		if (wakes[n].task == me) {
			mask = wakes[n].mask;
			*fd = wakes[n].fd;
			break;
		}
	ReleaseSemaphore(&lock);

	return mask;
}
