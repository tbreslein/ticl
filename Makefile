CFLAGS := -std=c23 -Wall -Wextra -Wpedantic
BUILD_DIR := build

TEST_SRCS := $(wildcard test/*.c)
SRCS := include/*.h test/*.c examples/*.c examples/test-multi/*.c
export CFLAGS

.PHONY: all test examples lint format-check format clean

all: format-check lint test examples

test:
	@sh scripts/test.sh test

examples:
	@sh scripts/test.sh examples examples/test-multi

lint:
	@sh scripts/lint.sh

format-check:
	clang-format --dry-run --Werror $(SRCS)

format:
	clang-format -i $(SRCS)

clean:
	rm -rf $(BUILD_DIR)
