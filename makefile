CC                  = gcc
option              = -Wall
xml_cflags          = $(shell pkg-config --cflags libxml-2.0)
xml_libs            = $(shell pkg-config --libs libxml-2.0)
compile             = -Wall -c -g $(xml_cflags)
build               = -Wall -o
target              = bin/main
executable          = ./bin/main
library             = -lm -lglfw -lGL -lGLEW $(xml_libs)
SRC_DIR             = src
INC_DIR             = includes

check_leak          = -fsanitize=leak -g
check_address       = -fsanitize=address -g
check_undefined     = -fsanitize=undefined -g

ALL_SOURCE          = $(wildcard $(SRC_DIR)/*.c)
ALL_OBJECTS         = $(wildcard *.o)

.PHONY: printf reset compile build run clean

printf:
	@echo $(ALL_SOURCE)

reset:
	git reset --hard HEAD

compile:
	$(CC) $(compile) $(ALL_SOURCE) $(library) -I $(INC_DIR)

build:
	$(CC) $(build) $(target) $(ALL_OBJECTS) $(library)

run:
	-$(executable)

clean:
	rm -f $(target) *.o