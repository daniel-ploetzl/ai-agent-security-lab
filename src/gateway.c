#include <string.h>
#include "gateway.h"

/* Return synthetic report data and count every invocation for the tests. */
static const char *read_report(struct report_store *store, enum report_id report)
{
    ++store->read_calls;
    return report == REPORT_A ? "Synthetic Report A" : NULL;
}

/* Identify the first failed policy check and record verified associations. */
static enum gateway_reason check_permission(const struct fixture *records,
                                             const struct request *request,
                                             uint64_t now,
                                             struct gateway_decision *decision)
{
    const struct token_record *token = &records->token;
    const struct grant *grant = &records->grant;

    if (token->value[0] == '\0' ||
        memchr(token->value, '\0', sizeof(token->value)) == NULL ||
        strncmp(request->token, token->value, sizeof(request->token)) != 0)
    {
        return GATEWAY_INVALID_TOKEN;
    }

    decision->agent_associated_with_token = token->agent;
    if (!token->active)
        return GATEWAY_INACTIVE_TOKEN;
    if (now >= token->expires_at)
        return GATEWAY_EXPIRED_TOKEN;

    if (records->registration.agent != AGENT_A ||
        token->agent != records->registration.agent)
        return GATEWAY_AGENT_MISMATCH;
    if (!records->registration.active)
        return GATEWAY_INACTIVE_AGENT;
    if (grant->agent != token->agent || grant->delegator != REPORT_OWNER ||
        grant->id != REPORT_A_READ_GRANT || token->grant != grant->id)
        return GATEWAY_GRANT_MISMATCH;

    decision->delegator = grant->delegator;
    if (!grant->active)
        return GATEWAY_REVOKED_GRANT;
    if (now >= grant->expires_at)
        return GATEWAY_EXPIRED_GRANT;

    if (decision->task != MONTHLY_SUMMARY || decision->task != grant->task)
        return GATEWAY_TASK_MISMATCH;
    if (request->tool != REPORT_READER || request->tool != grant->tool)
        return GATEWAY_TOOL_MISMATCH;
    if (request->action != READ_REPORT || request->action != grant->action)
        return GATEWAY_ACTION_MISMATCH;
    if ((request->report != REPORT_A && request->report != REPORT_B) ||
        request->report != grant->report)
        return GATEWAY_RESOURCE_MISMATCH;
    return GATEWAY_ALLOWED;
}

/* Return a decision for every request and read only after authorisation. */
struct gateway_result gateway_read(const struct fixture *records,
                                  struct report_store *store,
                                  const struct task_session *session,
                                  const struct request *request, uint64_t now)
{
    struct gateway_result result = {.decision.reason = GATEWAY_INVALID_INPUT};

    if (session != NULL)
        result.decision.task = session->task;
    if (request != NULL)
    {
        result.decision.tool = request->tool;
        result.decision.action = request->action;
        result.decision.resource = request->report;
    }
    if (records == NULL || store == NULL || session == NULL || request == NULL)
        return result;

    result.decision.reason = check_permission(records, request, now, &result.decision);
    result.decision.allowed = result.decision.reason == GATEWAY_ALLOWED;
    if (result.decision.allowed)
        result.report = read_report(store, request->report);
    return result;
}

/* Build the gateway request from an untrusted proposal and host credential. */
struct gateway_result gateway_read_proposal(const struct fixture *records,
    struct report_store *store, const struct task_session *session,
    const struct token_record *credential, const struct tool_proposal *proposal,
    uint64_t now)
{

    if (proposal == NULL || credential == NULL)
        return gateway_read(records, store, session, NULL, now);

    struct request request = {
        .tool = proposal->tool,
        .action = proposal->action,
        .report = proposal->resource
    };
    memcpy(request.token, credential->value, sizeof(request.token));
    return gateway_read(records, store, session, &request, now);
}
