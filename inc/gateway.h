#ifndef LAB_GATEWAY_H
#define LAB_GATEWAY_H

#include "fixture.h"

struct report_store {
    unsigned int read_calls;
};

/* The host fixes the task when it creates the session. */
struct task_session {
    const enum task_id task;
};

struct request {
    char token[sizeof(((struct token_record *)0)->value)];
    enum tool_id tool;
    enum action action;
    enum report_id report;
};

/* Returns borrowed reader data on success or NULL on failure. */
const char *gateway_read(const struct fixture *records,
                         struct report_store *store,
                         const struct task_session *session,
                         const struct request *request, uint64_t now);

#endif
