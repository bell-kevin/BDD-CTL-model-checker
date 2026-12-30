CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -pedantic -O2

TARGET=ctl_checker
TEST_TARGET=ctl_checker_tests

# The website runs this same program in the browser, as WebAssembly.
# On Ubuntu: apt install clang lld wasi-libc libclang-rt-18-dev-wasm32
WASM_CC=clang
WASM_FLAGS=--target=wasm32-wasi -Wl,--stack-first -Wl,-z,stack-size=1048576 -Wl,--strip-all
WASM_TARGET=../site/ctl_checker.wasm

all: $(TARGET)

$(TARGET): ctl_checker.c
	$(CC) $(CFLAGS) -o $@ $<

$(TEST_TARGET): test_ctl_checker.c ctl_checker.c
	$(CC) $(CFLAGS) -DCTL_CHECKER_NO_MAIN -o $@ test_ctl_checker.c

test: $(TEST_TARGET)
	./$(TEST_TARGET)

wasm: $(WASM_TARGET)

$(WASM_TARGET): ctl_checker.c
	$(WASM_CC) $(CFLAGS) $(WASM_FLAGS) -o $@ $<

clean:
	rm -f $(TARGET) $(TEST_TARGET) $(WASM_TARGET)

.PHONY: all clean test wasm
