\echo Use "CREATE EXTENSION mybgworker" to load this file. \quit

CREATE TABLE IF NOT EXISTS public.mybgworker_log (
    id serial PRIMARY KEY,
    log_time timestamp with time zone DEFAULT now(),
    message text
);

CREATE FUNCTION start_mybgworker()
RETURNS void
AS 'MODULE_PATHNAME', 'start_mybgworker'
LANGUAGE C STRICT;
