#include "postgres.h"
#include "fmgr.h"

#include "replication/logical.h"
#include "replication/output_plugin.h"
#include "utils/lsyscache.h"
#include "utils/builtins.h"
#include "lib/stringinfo.h"
#include "access/htup_details.h"

PG_MODULE_MAGIC;

/* Function prototypes for callbacks */
static void my_startup_cb(LogicalDecodingContext *ctx, OutputPluginOptions *options, bool is_init);
static void my_begin_cb(LogicalDecodingContext *ctx, ReorderBufferTXN *txn);
static void my_change_cb(LogicalDecodingContext *ctx, ReorderBufferTXN *txn, Relation relation, ReorderBufferChange *change);
static void my_commit_cb(LogicalDecodingContext *ctx, ReorderBufferTXN *txn, XLogRecPtr commit_lsn);
static void my_shutdown_cb(LogicalDecodingContext *ctx);

/* Helper function to format tuple columns into text */
static void print_tuple(StringInfo out, Relation relation, HeapTuple tuple);

/* Output plugin entrypoint */
void _PG_output_plugin_init(OutputPluginCallbacks *cb);
void
_PG_output_plugin_init(OutputPluginCallbacks *cb)
{
    AssertVariableIsOfType(&_PG_output_plugin_init, LogicalOutputPluginInit);

    cb->startup_cb = my_startup_cb;
    cb->begin_cb = my_begin_cb;
    cb->change_cb = my_change_cb;
    cb->commit_cb = my_commit_cb;
    cb->shutdown_cb = my_shutdown_cb;
}

/* Startup callback: define output mode */
static void
my_startup_cb(LogicalDecodingContext *ctx, OutputPluginOptions *options, bool is_init)
{
    options->output_type = OUTPUT_PLUGIN_TEXTUAL_OUTPUT;
}

/* Begin transaction callback */
static void
my_begin_cb(LogicalDecodingContext *ctx, ReorderBufferTXN *txn)
{
    OutputPluginPrepareWrite(ctx, true);
    appendStringInfo(ctx->out, "BEGIN xid:%u", txn->xid);
    OutputPluginWrite(ctx, true);
}

/* Commit transaction callback */
static void
my_commit_cb(LogicalDecodingContext *ctx, ReorderBufferTXN *txn, XLogRecPtr commit_lsn)
{
    OutputPluginPrepareWrite(ctx, true);
    appendStringInfo(ctx->out, "COMMIT xid:%u LSN:%X/%X", 
                     txn->xid, 
                     (uint32) (commit_lsn >> 32), 
                     (uint32) commit_lsn);
    OutputPluginWrite(ctx, true);
}

/* Shutdown callback */
static void
my_shutdown_cb(LogicalDecodingContext *ctx)
{
    /* Cleanup any allocated private_data if necessary */
}

/* Change callback: process individual DML writes */
static void
my_change_cb(LogicalDecodingContext *ctx, ReorderBufferTXN *txn,
             Relation relation, ReorderBufferChange *change)
{
    char *table_name;
    char *schema_name;

    table_name = RelationGetRelationName(relation);
    schema_name = get_namespace_name(RelationGetNamespace(relation));

    OutputPluginPrepareWrite(ctx, true);

    switch (change->action)
    {
        case REORDER_BUFFER_CHANGE_INSERT:
            appendStringInfo(ctx->out, "INSERT INTO %s.%s: ", schema_name, table_name);
            if (change->data.tp.newtuple)
            {
                print_tuple(ctx->out, relation, &change->data.tp.newtuple->tuple);
            }
            break;

        case REORDER_BUFFER_CHANGE_UPDATE:
            appendStringInfo(ctx->out, "UPDATE %s.%s: ", schema_name, table_name);
            if (change->data.tp.oldtuple)
            {
                appendStringInfoString(ctx->out, "OLD: ");
                print_tuple(ctx->out, relation, &change->data.tp.oldtuple->tuple);
                appendStringInfoString(ctx->out, " ");
            }
            if (change->data.tp.newtuple)
            {
                appendStringInfoString(ctx->out, "NEW: ");
                print_tuple(ctx->out, relation, &change->data.tp.newtuple->tuple);
            }
            break;

        case REORDER_BUFFER_CHANGE_DELETE:
            appendStringInfo(ctx->out, "DELETE FROM %s.%s: ", schema_name, table_name);
            if (change->data.tp.oldtuple)
            {
                print_tuple(ctx->out, relation, &change->data.tp.oldtuple->tuple);
            }
            else
            {
                appendStringInfoString(ctx->out, "key-only");
            }
            break;

        default:
            appendStringInfo(ctx->out, "UNKNOWN action: %d", (int)change->action);
            break;
    }

    OutputPluginWrite(ctx, true);
}

/* Helper function to iterate over columns and format them as text */
static void
print_tuple(StringInfo out, Relation relation, HeapTuple tuple)
{
    TupleDesc tupdesc;
    bool first = true;
    int i;

    tupdesc = RelationGetDescr(relation);

    appendStringInfoChar(out, '{');

    for (i = 0; i < tupdesc->natts; i++)
    {
        Form_pg_attribute attr = TupleDescAttr(tupdesc, i);
        char *colname;
        bool isnull;
        Datum val;

        /* Skip dropped/system columns */
        if (attr->attisdropped)
            continue;

        if (!first)
            appendStringInfoString(out, ", ");
        first = false;

        colname = NameStr(attr->attname);
        appendStringInfo(out, "\"%s\":", colname);

        val = heap_getattr(tuple, i + 1, tupdesc, &isnull);

        if (isnull)
        {
            appendStringInfoString(out, "null");
        }
        else
        {
            Oid typoutput;
            bool typisvarlena;
            char *output_str;

            getTypeOutputInfo(attr->atttypid, &typoutput, &typisvarlena);
            output_str = OidOutputFunctionCall(typoutput, val);
            
            appendStringInfo(out, "\"%s\"", output_str);
            pfree(output_str);
        }
    }

    appendStringInfoChar(out, '}');
}
