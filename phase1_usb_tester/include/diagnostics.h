#ifndef KM_DIAGNOSTICS_H
#define KM_DIAGNOSTICS_H

/* Single version source for XMB, UI, PRX, build targets and release files. */
#define KM_MAJOR 1
#define KM_MINOR 27
#define KM_STR_(v) #v
#define KM_STR(v) KM_STR_(v)
#define KM_VERSION KM_STR(KM_MAJOR) "." KM_STR(KM_MINOR)

/* Log startup milestones and error codes only. Never record keystrokes. */
void log_event(const char *format, ...) __attribute__((format(printf, 1, 2)));
int check_running(void);
void show_error(const char *stage, int code);

#endif
