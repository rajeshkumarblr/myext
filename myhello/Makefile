EXTENSION = myhello
DATA = myhello--0.0.1.sql
PGFILEDESC = "myhello - a simple echo extension"

MODULE_big = myhello
OBJS = src/myhello.o

PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)
