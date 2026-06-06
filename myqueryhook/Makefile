EXTENSION = myqueryhook
DATA = myqueryhook--0.0.1.sql
PGFILEDESC = "myqueryhook - simple executor and planner hooks"

MODULE_big = myqueryhook
OBJS = src/myqueryhook.o

PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)
