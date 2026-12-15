/*
 * Service-loop wake for libwebsockets on AROS.
 *
 * lws wakes a sleeping service loop (lws_cancel_service()) by writing to a
 * pipe that the loop polls. On AROS a pipe is a posixc descriptor, which
 * bsdsocket WaitSelect() cannot wait on, and a bsdsocket descriptor belongs
 * to the task that opened its library base. Instead, the service task
 * allocates an Exec signal; any task wakes it with Signal(), and poll()
 * waits for that signal in WaitSelect()'s signal mask. An unconnected UDP
 * socket stands in as the descriptor lws tracks: it never becomes readable
 * by itself, and poll() reports it readable when the signal arrives.
 *
 * lws_aros_wake_create() must run on the task that services the context.
 */
#ifndef LWS_AROS_WAKE_H
#define LWS_AROS_WAKE_H

int lws_aros_wake_create(int *fd);
int lws_aros_wake_signal(int fd);
void lws_aros_wake_close(int fd);

#endif
