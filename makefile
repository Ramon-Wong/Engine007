CC										= gcc
option									= -Wall
compile 								= -Wall -c -g
build									= -Wall -o
target									= bin/main
executable								= ./bin/main
library									= -lm -lglfw -lGL -lGLEW
SRC_DIR									= src
INC_DIR									= includes

check_leak								= -fsanitize=leak -g
check_address							= -fsanitize=address -g
check_undefined							= -fsanitize=undefined -g

ALL_SOURCE								= $(wildcard $(SRC_DIR)/*.c)
ALL_OBJECTS								= $(wildcard *.o)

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
