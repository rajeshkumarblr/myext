EXTENSION = mybgworker
DATA = mybgworker--0.0.1.sql
PGFILEDESC = "mybgworker - a custom background worker"

MODULE_big = mybgworker
OBJS = src/mybgworker.o

PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)
