\echo Use "CREATE EXTENSION myhello" to load this file. \quit

CREATE FUNCTION myecho(text)
RETURNS text
AS 'MODULE_PATHNAME', 'myecho'
LANGUAGE C IMMUTABLE STRICT;
