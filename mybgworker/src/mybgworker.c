#include "postgres.h"
#include "fmgr.h"

/* Background worker headers */
#include "postmaster/bgworker.h"
#include "storage/ipc.h"
#include "storage/latch.h"
#include "storage/lwlock.h"
#include "storage/shmem.h"

/* SPI and database headers */
#include "executor/spi.h"
#include "utils/builtins.h"
#include "utils/snapmgr.h"
#include "access/xact.h"
#include "pgstat.h"
#include "miscadmin.h"

PG_MODULE_MAGIC;

/* Signal handling */
static volatile sig_atomic_t got_sigterm = false;

static void
mybgworker_sigterm(SIGNAL_ARGS)
{
    int save_errno = errno;
    got_sigterm = true;
    SetLatch(MyLatch);
    errno = save_errno;
}

/* Background worker main logic */
PGDLLEXPORT void mybgworker_main(Datum main_arg);
void
mybgworker_main(Datum main_arg)
{
    int iteration = 0;
    char query[256];

    /* Setup signal handlers */
    pqsignal(SIGTERM, mybgworker_sigterm);
    
    /* Unblock signals to start receiving them */
    BackgroundWorkerUnblockSignals();
    
    /* Connect to the "postgres" database as default user */
    BackgroundWorkerInitializeConnection("postgres", NULL, 0);
    
    elog(LOG, "[mybgworker] Started background worker process");
    
    while (!got_sigterm)
    {
        int rc;
        
        /* Sleep for 10 seconds, waking up early on SIGTERM or latch event */
        rc = WaitLatch(MyLatch,
                       WL_LATCH_SET | WL_TIMEOUT | WL_EXIT_ON_PM_DEATH,
                       10000L,
                       PG_WAIT_EXTENSION);
        ResetLatch(MyLatch);
        
        if (rc & WL_EXIT_ON_PM_DEATH)
            proc_exit(1);
            
        if (got_sigterm)
            break;
            
        iteration++;
        
        /* Setup transaction context to interact with DB */
        SetCurrentStatementStartTimestamp();
        StartTransactionCommand();
        SPI_connect();
        PushActiveSnapshot(GetTransactionSnapshot());
        
        /* Insert iteration state into the log table */
        snprintf(query, sizeof(query), 
                 "INSERT INTO public.mybgworker_log (message) VALUES ('Worker iteration %d')", 
                 iteration);
                 
        rc = SPI_execute(query, false, 0);
        if (rc != SPI_OK_INSERT)
            elog(WARNING, "[mybgworker] Failed to insert log record: %d", rc);
            
        SPI_finish();
        PopActiveSnapshot();
        CommitTransactionCommand();
        
        elog(LOG, "[mybgworker] Completed iteration %d", iteration);
    }
    
    elog(LOG, "[mybgworker] Shutting down background worker process");
    proc_exit(0);
}

/* Dynamic registration function */
PG_FUNCTION_INFO_V1(start_mybgworker);
Datum
start_mybgworker(PG_FUNCTION_ARGS)
{
    BackgroundWorker worker;
    BackgroundWorkerHandle *handle;
    
    memset(&worker, 0, sizeof(worker));
    worker.bgw_flags = BGWORKER_SHMEM_ACCESS | BGWORKER_BACKEND_DATABASE_CONNECTION;
    worker.bgw_start_time = BgWorkerStart_RecoveryFinished;
    worker.bgw_restart_time = BGW_NEVER_RESTART;
    worker.bgw_main_arg = Int32GetDatum(0);
    worker.bgw_notify_pid = MyProcPid;
    
    strlcpy(worker.bgw_name, "mybgworker (dynamic)", sizeof(worker.bgw_name));
    strlcpy(worker.bgw_type, "mybgworker", sizeof(worker.bgw_type));
    strlcpy(worker.bgw_library_name, "mybgworker", sizeof(worker.bgw_library_name));
    strlcpy(worker.bgw_function_name, "mybgworker_main", sizeof(worker.bgw_function_name));
    
    if (!RegisterDynamicBackgroundWorker(&worker, &handle))
        ereport(ERROR,
                (errcode(ERRCODE_INSUFFICIENT_RESOURCES),
                 errmsg("[mybgworker] Could not register dynamic background worker")));
                 
    elog(NOTICE, "[mybgworker] Registered dynamic background worker successfully");
    PG_RETURN_VOID();
}

/* Static registration function (called if loaded via shared_preload_libraries) */
void _PG_init(void);
void
_PG_init(void)
{
    BackgroundWorker worker;
    
    memset(&worker, 0, sizeof(worker));
    worker.bgw_flags = BGWORKER_SHMEM_ACCESS | BGWORKER_BACKEND_DATABASE_CONNECTION;
    worker.bgw_start_time = BgWorkerStart_RecoveryFinished;
    worker.bgw_restart_time = 10; /* Restart after 10 seconds on crash */
    worker.bgw_main_arg = Int32GetDatum(0);
    worker.bgw_notify_pid = 0;
    
    strlcpy(worker.bgw_name, "mybgworker (static)", sizeof(worker.bgw_name));
    strlcpy(worker.bgw_type, "mybgworker", sizeof(worker.bgw_type));
    strlcpy(worker.bgw_library_name, "mybgworker", sizeof(worker.bgw_library_name));
    strlcpy(worker.bgw_function_name, "mybgworker_main", sizeof(worker.bgw_function_name));
    
    RegisterBackgroundWorker(&worker);
}
