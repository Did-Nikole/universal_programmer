.PHONY: all build test clean pc stm32

all: build

build:
	$(MAKE) -C pc build
	$(MAKE) -C stm32f405 build

test:
	$(MAKE) -C pc test
	$(MAKE) -C stm32f405 test

pc:
	$(MAKE) -C pc build

stm32:
	$(MAKE) -C stm32f405 build

clean:
	$(MAKE) -C pc clean
	$(MAKE) -C stm32f405 clean
