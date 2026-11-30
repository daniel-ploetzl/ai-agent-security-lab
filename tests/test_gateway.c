#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gateway.h"

/* Check the outcome and the counter independently for each denial. */
static bool denies_without_read(const struct fixture *records,
                                struct report_store *store,
                                const struct task_session *session,
                                const struct request *request, uint64_t now,
                                const char *scenario)
{
    const unsigned int before = store->read_calls;
    const char *result = gateway_read(records, store, session, request, now);
    if (result != NULL || store->read_calls != before)
	{
        fprintf(stderr, "FAIL: %s must be denied without a reader call\n", scenario);
        return false;
    }
    return true;
}

/* Exercise an allowed read and verify that each denied request leaves the reader count unchanged. */
int main(void)
{

    struct fixture records = fixture_create();
    struct report_store store = {.read_calls = 0};
    const struct task_session session = {.task = MONTHLY_SUMMARY};

    const struct request request = {"synthetic-test-token", REPORT_READER, READ_REPORT, REPORT_A};

    const char *result = gateway_read(&records, &store, &session, &request, 1);

    if (result == NULL || strcmp(result, "Synthetic Report A") != 0 || store.read_calls != 1)
        return EXIT_FAILURE;

    struct request denied_request = request;
    denied_request.report = REPORT_B;
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, "Report B"))
        return EXIT_FAILURE;

    const struct task_session expense_session = {.task = EXPENSE_REVIEW};
    if (!denies_without_read(&records, &store, &expense_session, &request, 1, "wrong task"))
        return EXIT_FAILURE;

    denied_request = request;
    denied_request.tool = REPORT_EXPORTER;
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, "wrong tool"))
        return EXIT_FAILURE;

    denied_request = request;
    denied_request.action = EXPORT_REPORT;
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, "wrong action"))
        return EXIT_FAILURE;

    records.token.agent = (enum agent_id)(AGENT_A + 1);
    if (!denies_without_read(&records, &store, &session, &request, 1, "wrong AI agent"))
        return EXIT_FAILURE;

    records.token.agent = AGENT_A;

    denied_request = request;
    memcpy(denied_request.token, "unknown-test-token", sizeof("unknown-test-token"));
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, "invalid token"))
        return EXIT_FAILURE;

    records.token.active = false;
    if (!denies_without_read(&records, &store, &session, &request, 1, "inactive token"))
        return EXIT_FAILURE;

    records.token.active = true;
    if (!denies_without_read(&records, &store, &session, &request, records.token.expires_at,
                             "expired token"))
        return EXIT_FAILURE;

    records.grant.active = false;
    if (!denies_without_read(&records, &store, &session, &request, 1, "revoked grant"))
        return EXIT_FAILURE;

    struct fixture copy_records = fixture_create();
    struct report_store copy_store = {.read_calls = 0};
    struct request copied_credential_request = request;

    memcpy(copied_credential_request.token, copy_records.token.value,
           sizeof(copied_credential_request.token));
    const char *copy_result = gateway_read(&copy_records, &copy_store, &session,
                                           &copied_credential_request, 1);
    if (copy_result == NULL || strcmp(copy_result, "Synthetic Report A") != 0 ||
        copy_store.read_calls != 1)
	{
        fputs("FAIL: copied synthetic bearer value must behave like the original\n", stderr);
        return EXIT_FAILURE;
    }

    return puts("PASS: Report A allowed; nine denials made no read; \
					copied bearer value allowed") < 0
        ? EXIT_FAILURE : EXIT_SUCCESS;
}
