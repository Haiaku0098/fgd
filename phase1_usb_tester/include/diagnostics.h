#ifndef KM_DIAGNOSTICS_H
#define KM_DIAGNOSTICS_H

#ifndef KM_VERSION
#define KM_VERSION "1.20"
#endif

/* Log startup milestones and error codes only. Never record keystrokes. */
void log_event(const char *format, ...) __attribute__((format(printf, 1, 2)));
int check_running(void);
void show_error(const char *stage, int code);

#endif
