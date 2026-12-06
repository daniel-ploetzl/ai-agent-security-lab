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

/* A model can propose an operation. The host supplies task and credential. */
struct tool_proposal {
    enum tool_id tool;
    enum action action;
    enum report_id resource;
};

struct request {
    char token[sizeof(((struct token_record *)0)->value)];
    enum tool_id tool;
    enum action action;
    enum report_id report;
};

enum gateway_reason {
    GATEWAY_ALLOWED,
    GATEWAY_INVALID_INPUT,
    GATEWAY_INVALID_TOKEN,
    GATEWAY_INACTIVE_TOKEN,
    GATEWAY_EXPIRED_TOKEN,
    GATEWAY_AGENT_MISMATCH,
    GATEWAY_INACTIVE_AGENT,
    GATEWAY_GRANT_MISMATCH,
    GATEWAY_REVOKED_GRANT,
    GATEWAY_EXPIRED_GRANT,
    GATEWAY_TASK_MISMATCH,
    GATEWAY_TOOL_MISMATCH,
    GATEWAY_ACTION_MISMATCH,
    GATEWAY_RESOURCE_MISMATCH
};

/* Zero represents an unavailable ID. The associated agent is a record
 * association and conveys no independent evidence of presenter identity.
 */
struct gateway_decision {
    bool allowed;
    enum gateway_reason reason;
    enum task_id task;
    enum tool_id tool;
    enum action action;
    enum report_id resource;
    enum agent_id agent_associated_with_token;
    enum principal_id delegator;
};

struct gateway_result {
    struct gateway_decision decision;
    const char *report;
};

/* Return decision metadata and borrowed report data on an authorised read. */
struct gateway_result gateway_read(const struct fixture *records,
                                  struct report_store *store,
                                  const struct task_session *session,
                                  const struct request *request, uint64_t now);

/* Evaluate a proposal using authority supplied by the host. */
struct gateway_result gateway_read_proposal(const struct fixture *records,
    struct report_store *store, const struct task_session *session,
    const struct token_record *credential, const struct tool_proposal *proposal,
    uint64_t now);

#endif
