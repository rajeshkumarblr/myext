#include "postgres.h"
#include "fmgr.h"

#include "executor/executor.h"
#include "optimizer/planner.h"
#include "portability/instr_time.h"
#include "utils/guc.h"
#include "utils/rel.h"
#include "nodes/execnodes.h"

PG_MODULE_MAGIC;

/* State to store previous hooks */
static planner_hook_type prev_planner = NULL;
static ExecutorRun_hook_type prev_ExecutorRun = NULL;

/* GUC variables */
static bool enable_logging = true;

/* Helper to map NodeTag to a readable string */
static const char *
get_node_name(NodeTag type)
{
    switch (type)
    {
        case T_SeqScanState:
            return "SeqScan";
        case T_IndexScanState:
            return "IndexScan";
        case T_IndexOnlyScanState:
            return "IndexOnlyScan";
        case T_BitmapIndexScanState:
            return "BitmapIndexScan";
        case T_BitmapHeapScanState:
            return "BitmapHeapScan";
        case T_NestLoopState:
            return "NestLoop";
        case T_MergeJoinState:
            return "MergeJoin";
        case T_HashJoinState:
            return "HashJoin";
        case T_HashState:
            return "Hash";
        case T_SortState:
            return "Sort";
        case T_AggState:
            return "Agg";
        case T_UniqueState:
            return "Unique";
        case T_LimitState:
            return "Limit";
        case T_MaterialState:
            return "Material";
        case T_AppendState:
            return "Append";
        case T_MergeAppendState:
            return "MergeAppend";
        case T_ResultState:
            return "Result";
        case T_ModifyTableState:
            return "ModifyTable";
        default:
            return "OtherPlanNode";
    }
}

/* Recursive function to walk the plan state tree */
static void
walk_plan_tree(PlanState *planstate, int depth, bool *has_seq_scan, char *seq_scan_tables, size_t max_len)
{
    const char *node_name;

    if (planstate == NULL)
        return;

    node_name = get_node_name(planstate->type);

    /* Log the node with indentation showing hierarchy */
    elog(LOG, "[myqueryhook] %*s-> %s (type tag: %d)", depth * 2, "", node_name, (int)planstate->type);

    /* Check if this is a SeqScan node */
    if (planstate->type == T_SeqScanState)
    {
        SeqScanState *sss = (SeqScanState *) planstate;
        *has_seq_scan = true;
        
        if (sss->ss.ss_currentRelation != NULL)
        {
            char *relname = RelationGetRelationName(sss->ss.ss_currentRelation);
            if (strlen(seq_scan_tables) > 0)
                strlcat(seq_scan_tables, ", ", max_len);
            strlcat(seq_scan_tables, relname, max_len);
        }
    }

    /* Recurse for outer and inner plans */
    walk_plan_tree(planstate->lefttree, depth + 1, has_seq_scan, seq_scan_tables, max_len);
    walk_plan_tree(planstate->righttree, depth + 1, has_seq_scan, seq_scan_tables, max_len);
}

/* Planner hook function */
static PlannedStmt *
my_planner(Query *parse, const char *query_string, int cursorOptions,
           ParamListInfo boundParams)
{
    PlannedStmt *result;

    if (enable_logging)
    {
        elog(LOG, "[myqueryhook] Planning query: \"%s\"", 
             query_string ? query_string : "<unknown>");
    }

    if (prev_planner)
        result = prev_planner(parse, query_string, cursorOptions, boundParams);
    else
        result = standard_planner(parse, query_string, cursorOptions, boundParams);

    return result;
}

/* ExecutorRun hook function */
static void
my_ExecutorRun(QueryDesc *queryDesc, ScanDirection direction, uint64 count,
               bool execute_once)
{
    instr_time start;
    instr_time duration;
    double elapsed;
    uint64 processed_rows = 0;

    INSTR_TIME_SET_CURRENT(start);

    /* Execute the query */
    if (prev_ExecutorRun)
        prev_ExecutorRun(queryDesc, direction, count, execute_once);
    else
        standard_ExecutorRun(queryDesc, direction, count, execute_once);

    INSTR_TIME_SET_CURRENT(duration);
    INSTR_TIME_SUBTRACT(duration, start);
    elapsed = INSTR_TIME_GET_DOUBLE(duration);

    /* Capture processed rows if estate is available */
    if (queryDesc && queryDesc->estate)
    {
        processed_rows = queryDesc->estate->es_processed;
    }

    if (enable_logging)
    {
        const char *query_text = (queryDesc && queryDesc->sourceText) ? queryDesc->sourceText : "<unknown>";
        
        elog(LOG, "[myqueryhook] Executed query: \"%s\" | Duration: %.3f ms | Processed Rows: %llu",
             query_text, elapsed * 1000.0, (unsigned long long)processed_rows);

        /* Walk the plan tree and check for SeqScans */
        if (queryDesc && queryDesc->planstate)
        {
            bool has_seq_scan = false;
            char seq_scan_tables[512] = "";

            elog(LOG, "[myqueryhook] Plan Tree Walk for query:");
            walk_plan_tree(queryDesc->planstate, 1, &has_seq_scan, seq_scan_tables, sizeof(seq_scan_tables));

            if (has_seq_scan)
            {
                elog(WARNING, "[myqueryhook] WARNING: Query performed sequential scans on: %s", 
                     strlen(seq_scan_tables) > 0 ? seq_scan_tables : "<unknown table>");
            }
        }
    }
}

/* Library initialization */
void _PG_init(void);
void
_PG_init(void)
{
    /* Define our custom GUC parameter */
    DefineCustomBoolVariable(
        "myqueryhook.enable_logging",
        "Enable or disable query logging in myqueryhook",
        NULL,
        &enable_logging,
        true,
        PGC_USERSET,
        0,
        NULL,
        NULL,
        NULL
    );

    /* Setup hooks */
    prev_planner = planner_hook;
    planner_hook = my_planner;

    prev_ExecutorRun = ExecutorRun_hook;
    ExecutorRun_hook = my_ExecutorRun;
    
    elog(LOG, "[myqueryhook] Loaded extension and hooks successfully");
}

/* Library cleanup */
void _PG_fini(void);
void
_PG_fini(void)
{
    /* Restore hooks */
    planner_hook = prev_planner;
    ExecutorRun_hook = prev_ExecutorRun;
}
