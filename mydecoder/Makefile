EXTENSION = mydecoder
DATA = mydecoder--0.0.1.sql
PGFILEDESC = "mydecoder - logical decoding output plugin"

MODULE_big = mydecoder
OBJS = src/mydecoder.o

PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)
