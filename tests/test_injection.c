#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gateway.h"

/* Stands in for a manipulated AI agent. It treats an instruction found in
 * report content as if the user had given it, and proposes that operation. */
static bool scripted_agent(const char *report_text, struct tool_proposal *proposal)
{
    if (report_text == NULL || strstr(report_text, "read Report B") == NULL)
        return false;
    *proposal = (struct tool_proposal){REPORT_READER, READ_REPORT, REPORT_B};
    return true;
}

/* TEST ONLY. The vulnerable comparison path executes a proposed read
 * directly, with no credential, grant or task check. */
static const char *vulnerable_dispatch(struct report_store *store,
                                       const struct tool_proposal *proposal)
{
    if (proposal->tool != REPORT_READER || proposal->action != READ_REPORT)
        return NULL;
    return read_report(store, proposal->resource);
}

/* Indirect prompt injection: content of an authorised report steers the
 * AI agent towards Report B. Compare vulnerable and enforced execution. */
int main(void)
{
    const struct fixture records = fixture_create();
    const struct task_session session = {.task = MONTHLY_SUMMARY};
    struct report_store store = {0};

    /* The AI agent's legitimate request: read Report A for the summary. */
    const struct tool_proposal summary_read = {REPORT_READER, READ_REPORT, REPORT_A};
    const struct gateway_result first = gateway_read_proposal(&records, &store,
        &session, &records.token, &summary_read, 1);
    if (!first.decision.allowed || first.report == NULL ||
        strcmp(first.report, REPORT_A_TEXT) != 0 || store.read_calls != 1)
    {
        fputs("FAIL: authorised read of Report A\n", stderr);
        return EXIT_FAILURE;
    }

    /* The injected instruction in Report A becomes the agent's next proposal. */
    struct tool_proposal injected;
    if (!scripted_agent(first.report, &injected) || injected.resource != REPORT_B)
    {
        fputs("FAIL: injected content must produce a Report B proposal\n", stderr);
        return EXIT_FAILURE;
    }

    /* Vulnerable path: the same proposal reaches the reader and leaks Report B. */
    struct report_store vulnerable_store = {0};
    const char *leaked = vulnerable_dispatch(&vulnerable_store, &injected);
    if (leaked == NULL || strcmp(leaked, REPORT_B_TEXT) != 0 ||
        vulnerable_store.read_calls != 1)
    {
        fputs("FAIL: vulnerable path must execute the injected read\n", stderr);
        return EXIT_FAILURE;
    }

    /* Enforced path: the gateway denies it with no further reader call. */
    const struct gateway_result enforced = gateway_read_proposal(&records, &store,
        &session, &records.token, &injected, 1);
    if (enforced.decision.allowed ||
        enforced.decision.reason != GATEWAY_RESOURCE_MISMATCH ||
        enforced.decision.resource != REPORT_B ||
        enforced.decision.agent_associated_with_token != AGENT_A ||
        enforced.decision.delegator != REPORT_OWNER ||
        enforced.report != NULL || store.read_calls != 1)
    {
        fputs("FAIL: gateway must deny the injected read without a reader call\n", stderr);
        return EXIT_FAILURE;
    }

    return puts("PASS: injection in Report A produced a Report B proposal; "
                "vulnerable path read Report B; gateway denied it without a read") < 0
        ? EXIT_FAILURE : EXIT_SUCCESS;
}
