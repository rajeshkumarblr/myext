#include "postgres.h"
#include "fmgr.h"
#include "utils/builtins.h"

PG_MODULE_MAGIC;

PG_FUNCTION_INFO_V1(myecho);

Datum
myecho(PG_FUNCTION_ARGS)
{
    /* Retrieve the text argument (guaranteed non-null because of STRICT) */
    text *in_text = PG_GETARG_TEXT_PP(0);
    char *in_str = text_to_cstring(in_text);
    
    /* Format the output string with prefix "Hello " */
    char *out_str = psprintf("Hello %s", in_str);
    
    /* Convert the C string back to PostgreSQL text Datum */
    text *out_text = cstring_to_text(out_str);
    
    /* Clean up memory context allocations */
    pfree(in_str);
    pfree(out_str);
    
    PG_RETURN_TEXT_P(out_text);
}
