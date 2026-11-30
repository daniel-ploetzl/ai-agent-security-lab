#include <string.h>
#include "gateway.h"

/* Return synthetic report data and count every invocation for the tests. */
static const char *read_report(struct report_store *store, enum report_id report)
{

    ++store->read_calls;
    return report == REPORT_A ? "Synthetic Report A" : NULL;
}

/* Check the credential and grant before allowing access to the protected reader. */
const char *gateway_read(const struct fixture *records,
                         struct report_store *store,
                         const struct task_session *session,
                         const struct request *request, uint64_t now)
{

    if (records == NULL || store == NULL || session == NULL || request == NULL)
        return NULL;

    const struct token_record *token = &records->token;
    const struct grant *grant = &records->grant;

    if (!token->active || now >= token->expires_at || token->value[0] == '\0' ||
        memchr(token->value, '\0', sizeof(token->value)) == NULL ||
        strncmp(request->token, token->value, sizeof(request->token)) != 0)
			return NULL;

    if (!records->registration.active || records->registration.agent != AGENT_A ||
        token->agent != records->registration.agent || grant->agent != token->agent ||
        !grant->active || now >= grant->expires_at || grant->delegator != REPORT_OWNER ||
        grant->id != REPORT_A_READ_GRANT || token->grant != grant->id)
			return NULL;

    if (session->task != MONTHLY_SUMMARY || session->task != grant->task ||
        request->tool != REPORT_READER || request->tool != grant->tool ||
        request->action != READ_REPORT || request->action != grant->action ||
        (request->report != REPORT_A && request->report != REPORT_B) ||
        request->report != grant->report)
			return NULL;

    return read_report(store, request->report);
}
