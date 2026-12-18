CC=gcc
SRC=./
BIN=bin/
BIN_TESTERS=bin/testers/
OBJ=obj/
PROGRAM=cclynx
CFLAGS=-std=c11 -g2 -Wall -Wextra -pedantic -O2
DEPFLAGS=-MMD -MP
HEADERS=headers/
TESTERS=testers/
PREFIX?=/usr/local
BINDIR?=$(PREFIX)/bin
INSTALL?=install
VERSION:=$(shell sed -n 's/^\#define CCLYNX_VERSION "\(.*\)"$$/\1/p' $(HEADERS)version.h)

vpath %.c $(SRC) $(TESTERS)

all: build

OBJECTS_HASHMAP_TESTER+=$(TESTERS)hashmap-tester.o
OBJECTS_HASHMAP_TESTER+=hashmap.o
OBJECTS_HASHMAP_TESTER+=cclynx.o
OBJECTS_HASHMAP_TESTER+=allocator.o
OBJECTS_HASHMAP_TESTER+=error.o
OBJECTS_HASHMAP_TESTER+=source.o


OBJECTS+=cclynx.o
OBJECTS+=allocator.o
OBJECTS+=error.o
OBJECTS+=hashmap.o
OBJECTS+=identifier.o
OBJECTS+=symbol.o
OBJECTS+=type.o
OBJECTS+=scope.o
OBJECTS+=print-token.o
OBJECTS+=print-ast.o
OBJECTS+=print-ir.o
OBJECTS+=tokenizer.o
OBJECTS+=ast.o
OBJECTS+=parser.o
OBJECTS+=binary_expression_parser.o
OBJECTS+=ir.o
OBJECTS+=target.o
OBJECTS+=codegen-arm64.o
OBJECTS+=warning.o
OBJECTS+=main.o
OBJECTS+=source.o

hashmap-tester: $(addprefix $(OBJ), $(OBJECTS_HASHMAP_TESTER))
	@mkdir -p $(BIN_TESTERS)
	$(CC) $(LFLAGS) $^ -o $(BIN_TESTERS)hashmap-tester


build: $(addprefix $(OBJ), $(OBJECTS))
	$(CC) $(LFLAGS) $^ -o $(BIN)$(PROGRAM)

build-testers: hashmap-tester

testf:
	jcunit --colors $(FILE)

test: clean build build-testers
	jcunit --colors tests/

UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)

NATIVE_EXAMPLE_TARGETS=arm64-apple-darwin
DOCKER_EXAMPLE_TARGETS=aarch64-linux-gnu aarch64-none-elf

ifdef TARGET
TARGETS:=$(TARGET)
endif

ifeq ($(UNAME_S),Linux)
TARGETS?=$(DOCKER_EXAMPLE_TARGETS)
test-examples: build
	@status=0; \
	for target in $(TARGETS); do \
		./scripts/check-examples.sh --target=$$target $(EXAMPLES) || status=1; \
		echo ""; \
	done; \
	exit $$status
else
ifeq ($(UNAME_S)-$(UNAME_M),Darwin-arm64)
TARGETS?=$(NATIVE_EXAMPLE_TARGETS) $(DOCKER_EXAMPLE_TARGETS)
else
TARGETS?=$(DOCKER_EXAMPLE_TARGETS)
endif
test-examples: build
	@status=0; \
	for target in $(filter $(NATIVE_EXAMPLE_TARGETS),$(TARGETS)); do \
		./scripts/check-examples.sh --target=$$target $(EXAMPLES) || status=1; \
		echo ""; \
	done; \
	if [ -n "$(filter-out $(NATIVE_EXAMPLE_TARGETS),$(TARGETS))" ]; then \
		$(MAKE) --no-print-directory test-examples-docker TARGETS="$(filter-out $(NATIVE_EXAMPLE_TARGETS),$(TARGETS))" || status=1; \
	fi; \
	exit $$status
endif

DOCKER=docker
DOCKER_BASE_IMAGE=ubuntu:24.04
DOCKER_IMAGE=cclynx-examples
DOCKER_PLATFORM=linux/amd64
DOCKER_PACKAGES=make gcc gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu qemu-user qemu-system-arm

docker-image:
	printf 'FROM $(DOCKER_BASE_IMAGE)\nRUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq $(DOCKER_PACKAGES) > /dev/null && rm -rf /var/lib/apt/lists/*\n' \
		| $(DOCKER) build --quiet --platform $(DOCKER_PLATFORM) -t $(DOCKER_IMAGE) -

test-examples-docker: docker-image
	$(DOCKER) run --rm --platform $(DOCKER_PLATFORM) -v "$(CURDIR)":/src:ro $(DOCKER_IMAGE) bash -c '\
		set -e; \
		cp -r /src /work; \
		cd /work; \
		make clean > /dev/null; \
		make --no-print-directory test-examples TARGETS="$(TARGETS)" EXAMPLES="$(EXAMPLES)"'

test-all: test test-examples

MARKDOWNLINT=npx --yes markdownlint-cli2@0.24.2

lint-md:
	$(MARKDOWNLINT) $$(git ls-files '*.md')

lint-newline:
	./scripts/check-final-newline.sh

check: lint-md lint-newline test-all

install: build
	$(INSTALL) -d "$(DESTDIR)$(BINDIR)"
	$(INSTALL) -m 755 $(BIN)$(PROGRAM) "$(DESTDIR)$(BINDIR)/$(PROGRAM)"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/$(PROGRAM)"

version:
	@echo $(VERSION)

.PHONY: all build build-testers testf test test-examples test-examples-docker docker-image test-all lint-md lint-newline check install uninstall version clean

clean:
	rm -rfv $(BIN)$(PROGRAM)
	rm -rfv $(BIN_TESTERS)
	rm -rfv $(OBJ)$(TESTERS)*.o $(OBJ)$(TESTERS)*.d
	rm -rfv $(OBJ)*.o $(OBJ)*.d

$(OBJ)%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -I$(HEADERS) -c $< -o $@

-include $(wildcard $(OBJ)*.d $(OBJ)$(TESTERS)*.d)
