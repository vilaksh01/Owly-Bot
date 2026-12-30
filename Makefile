# Common tasks. Everything real lives in tools/check.py and PlatformIO; this is only shorter to type.
.PHONY: help check quick test bridge-test build flash design simulate clean
help:
	@echo "make check        everything a change has to pass (builds the firmware)"
	@echo "make quick        the same without the firmware build"
	@echo "make test         the logic tests, with the memory checks on"
	@echo "make bridge-test  the computer side and the tools"
	@echo "make build        the firmware, warnings as errors"
	@echo "make flash        build and install on a Core2 over USB (the screen freezes for a minute or two)"
	@echo "make design       rewrite design/ from the firmware's own colours and grid"
	@echo "make simulate APP=examples/03-move.lua"
check:
	python3 tools/check.py
quick:
	python3 tools/check.py --quick
test:
	sh firmware/test/run.sh
bridge-test:
	python3 -m unittest discover -b -s test
build:
	cd firmware && PLATFORMIO_BUILD_SRC_FLAGS=-Werror pio run -e core2
flash:
	cd firmware && pio run -e core2 -t upload
design:
	python3 tools/design.py
simulate:
	python3 tools/simulate.py $(APP)
clean:
	cd firmware && pio run -e core2 -t clean
