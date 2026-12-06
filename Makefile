PREFIX ?= /usr/local

.PHONY: all compiler std test install uninstall clean

all: compiler std

compiler:
	$(MAKE) -C compiler all lib

std: compiler
	bash scripts/build_std_so.sh
	./compiler/build/ulang++ build --target linux -o compiler/build/ulang-lib tools/lib_installer.upp
	cp -f compiler/build/ulang-lib compiler/build/ulib

test: compiler
	$(MAKE) -C compiler test

install: all
	bash installer/install.sh --prefix "$(PREFIX)"

uninstall:
	bash installer/install.sh --uninstall --prefix "$(PREFIX)"

clean:
	$(MAKE) -C compiler clean
	rm -rf result/std/*.so
