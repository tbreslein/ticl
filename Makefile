CFLAGS := -std=c23 -Wall -Wextra
BUILD_DIR := build

TEST_SRCS := $(wildcard test/*.c)
SRCS := include/*.h test/*.c examples/*.c
export CFLAGS

.PHONY: all test lint format-check format clean

all: test

test:
	@sh scripts/test.sh

lint:
	@sh scripts/lint.sh

format-check:
	clang-format --dry-run --Werror $(SRCS)

format:
	clang-format -i $(SRCS)

clean:
	rm -rf $(BUILD_DIR)
