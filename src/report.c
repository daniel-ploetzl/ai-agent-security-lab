#include <stddef.h>
#include "report.h"

/* Return synthetic report data and count every invocation for the tests. */
const char *read_report(struct report_store *store, enum report_id report)
{
    if (store == NULL)
        return NULL;
    ++store->read_calls;
    if (report == REPORT_A)
        return REPORT_A_TEXT;
    if (report == REPORT_B)
        return REPORT_B_TEXT;
    return NULL;
}
