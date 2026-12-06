# Copyright 2026 ULang++ Programming Language
# SPDX-License-Identifier: Apache-2.0

.PHONY: build test
build:
	$(MAKE) -C compiler
test:
	$(MAKE) -C compiler test
