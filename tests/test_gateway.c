#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gateway.h"

static const char *read_report(void *context, enum report_id report)
{
    unsigned *calls = context;
    ++*calls;
    return report == REPORT_A ? "Synthetic Report A" : NULL;
}

/* Check the outcome and the counter independently for each denial. */
static bool denies_without_read(const struct gateway *gateway,
                                const struct request *request, uint64_t now,
                                const unsigned *calls, const char *scenario)
{
    const unsigned before = *calls;
    const char *result = gateway_read(gateway, request, now);
    if (result != NULL || *calls != before)
	{
        fprintf(stderr, "FAIL: %s must be denied without a reader call\n", scenario);
        return false;
    }
    return true;
}

int main(void)
{
    struct fixture records = fixture_create();
    unsigned calls = 0;
    const struct gateway gateway = {&records, read_report, &calls};
    const struct request request = {"synthetic-test-token", READ_REPORT, REPORT_A};
    const char *result = gateway_read(&gateway, &request, 1);
    if (result == NULL || strcmp(result, "Synthetic Report A") != 0 || calls != 1)
        return EXIT_FAILURE;

    struct request denied_request = request;
    denied_request.report = REPORT_B;
    if (!denies_without_read(&gateway, &denied_request, 1, &calls, "Report B"))
        return EXIT_FAILURE;

    records.token.agent = (enum agent_id)(AGENT_A + 1);
    if (!denies_without_read(&gateway, &request, 1, &calls, "wrong AI agent"))
        return EXIT_FAILURE;

    records.token.agent = AGENT_A;

    if (!denies_without_read(&gateway, &request, records.token.expires_at,
                             &calls, "expired token"))
        return EXIT_FAILURE;

    records.grant.active = false;
    if (!denies_without_read(&gateway, &request, 1, &calls, "revoked grant"))
        return EXIT_FAILURE;

    return puts("PASS: Report A allowed; Report B, wrong AI agent, expired token and revoked grant denied without reader calls") < 0
        ? EXIT_FAILURE : EXIT_SUCCESS;
}
