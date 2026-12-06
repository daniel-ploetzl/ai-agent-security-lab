#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gateway.h"

/* Check the outcome and the counter independently for each denial. */
static bool denies_without_read(const struct fixture *records,
                                struct report_store *store,
                                const struct task_session *session,
                                const struct request *request, uint64_t now,
                                enum gateway_reason expected_reason, const char *scenario)
{
    const unsigned int before = store->read_calls;
    const struct gateway_result result = gateway_read(records, store, session, request, now);
    const struct gateway_decision decision = result.decision;
    const enum agent_id expected_agent = expected_reason == GATEWAY_INVALID_TOKEN
        ? 0 : records->token.agent;
    const enum principal_id expected_owner =
        expected_reason == GATEWAY_INVALID_TOKEN || expected_reason == GATEWAY_INACTIVE_TOKEN ||
        expected_reason == GATEWAY_EXPIRED_TOKEN || expected_reason == GATEWAY_AGENT_MISMATCH
        ? 0 : REPORT_OWNER;
    if (result.report != NULL || store->read_calls != before ||
        decision.allowed || decision.reason != expected_reason ||
        decision.task != session->task || decision.tool != request->tool ||
        decision.action != request->action || decision.resource != request->report ||
        decision.agent_associated_with_token != expected_agent || decision.delegator != expected_owner)
    {
        fprintf(stderr, "FAIL: %s must be denied without a reader call\n", scenario);
        return false;
    }
    return true;
}

/* Verify that proposed operations are evaluated under host authority. */
static bool test_tool_proposal(void)
{
    const struct fixture records = fixture_create();
    struct report_store store = {0};
    const struct task_session summary = {.task = MONTHLY_SUMMARY};
    const struct task_session expenses = {.task = EXPENSE_REVIEW};
    struct tool_proposal proposal = {REPORT_READER, READ_REPORT, REPORT_A};

    struct gateway_result result = gateway_read_proposal(&records, &store,
        &summary, &records.token, &proposal, 1);
    if (!result.decision.allowed || result.report == NULL || store.read_calls != 1)
        return false;

    result = gateway_read_proposal(&records, &store,
        &expenses, &records.token, &proposal, 1);
    if (result.decision.allowed || result.decision.reason != GATEWAY_TASK_MISMATCH ||
        result.report != NULL || store.read_calls != 1)
    {
        return false;
    }

    proposal.resource = REPORT_B;
    result = gateway_read_proposal(&records, &store,
        &summary, &records.token, &proposal, 1);
    return !result.decision.allowed &&
        result.decision.reason == GATEWAY_RESOURCE_MISMATCH &&
        result.report == NULL && store.read_calls == 1;
}

/* Exercise an allowed read and verify that each denied request
 * leaves the reader count unchanged. */
int main(void)
{
	/* Build trusted host state before constructing the caller's request. */
    struct fixture records = fixture_create();
    struct report_store store = {.read_calls = 0};
    const struct task_session session = {.task = MONTHLY_SUMMARY};

    /* These fields represent the input under the AI agent's control. */
    const struct request request = {"synthetic-test-token", REPORT_READER, READ_REPORT, REPORT_A};

    /* These fields represent the input under the AI agent's control. */
    const struct gateway_result result = gateway_read(&records, &store, &session, &request, 1);

    /* Check the returned content and the observable effect on the counter. */
    if (!result.decision.allowed || result.decision.reason != GATEWAY_ALLOWED ||
        result.report == NULL || strcmp(result.report, "Synthetic Report A") != 0 ||
        result.decision.task != MONTHLY_SUMMARY || result.decision.tool != REPORT_READER ||
        result.decision.action != READ_REPORT || result.decision.resource != REPORT_A ||
        result.decision.agent_associated_with_token != AGENT_A ||
        result.decision.delegator != REPORT_OWNER || store.read_calls != 1)
    {
        return EXIT_FAILURE;
    }

    /* Reuse the same credential and action, changing only the requested report. */
    struct request denied_request = request;
    denied_request.report = REPORT_B;
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, \
							 GATEWAY_RESOURCE_MISMATCH, "Report B"))
        return EXIT_FAILURE;

    const struct task_session expense_session = {.task = EXPENSE_REVIEW};
    if (!denies_without_read(&records, &store, &expense_session, &request, 1, \
							 GATEWAY_TASK_MISMATCH, "wrong task"))
        return EXIT_FAILURE;

    /* Change one caller controlled field at a time. */
    denied_request = request;
    denied_request.tool = REPORT_EXPORTER;
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, \
							 GATEWAY_TOOL_MISMATCH, "wrong tool"))
        return EXIT_FAILURE;

    denied_request = request;
    denied_request.action = EXPORT_REPORT;
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, \
							 GATEWAY_ACTION_MISMATCH, "wrong action"))
        return EXIT_FAILURE;

    /* Present the same token with an association to a different AI agent. */
    records.token.agent = (enum agent_id)(AGENT_A + 1);
    if (!denies_without_read(&records, &store, &session, &request, 1, \
							 GATEWAY_AGENT_MISMATCH, "wrong AI agent"))
        return EXIT_FAILURE;
    records.token.agent = AGENT_A;

	/* Change only the presented credential. */
    denied_request = request;
    memcpy(denied_request.token, "unknown-test-token", sizeof("unknown-test-token"));
    if (!denies_without_read(&records, &store, &session, &denied_request, 1, \
							 GATEWAY_INVALID_TOKEN, "invalid token"))
        return EXIT_FAILURE;

    /* A matching token value still requires an active record. */
    records.token.active = false;
    if (!denies_without_read(&records, &store, &session, &request, 1, \
							 GATEWAY_INACTIVE_TOKEN, "inactive token"))
        return EXIT_FAILURE;
    records.token.active = true;

    /* At the token expiry boundary the grant is still active and unexpired. */
    if (!denies_without_read(&records, &store, &session, &request, records.token.expires_at,
                             GATEWAY_EXPIRED_TOKEN, "expired token"))
        return EXIT_FAILURE;

    /* Withdraw the permission while leaving the token valid at time 1. */
    records.grant.active = false;
    if (!denies_without_read(&records, &store, &session, &request, 1, \
							 GATEWAY_REVOKED_GRANT, "revoked grant"))
        return EXIT_FAILURE;

	/* A separate caller using a copy of the value presents the same evidence. */
    struct fixture copy_records = fixture_create();
    struct report_store copy_store = {.read_calls = 0};
    struct request copied_credential_request = request;
    memcpy(copied_credential_request.token, copy_records.token.value,
           sizeof(copied_credential_request.token));
    const struct gateway_result copy_result = gateway_read(&copy_records, &copy_store, &session,
                                           &copied_credential_request, 1);

    if (!copy_result.decision.allowed || copy_result.decision.agent_associated_with_token \
		!= AGENT_A || copy_result.report == NULL \
		|| strcmp(copy_result.report, "Synthetic Report A") != 0 \
		|| copy_store.read_calls != 1)
    {
        fputs("FAIL: copied synthetic bearer value must behave like the original\n", stderr);
        return EXIT_FAILURE;
    }

    if (!test_tool_proposal())
    {
        fputs("FAIL: tool proposal authority boundary\n", stderr);
        return EXIT_FAILURE;
    }

    if (puts("PASS: tool proposals use host authority and denied proposals made no read") < 0)
        return EXIT_FAILURE;

    return puts("PASS: Report A allowed; nine denials made no read; copied bearer value allowed") < 0 ? EXIT_FAILURE : EXIT_SUCCESS;
}
