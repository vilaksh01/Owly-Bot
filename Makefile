# Common tasks. Everything real lives in tools/check.py and PlatformIO; this is only shorter to type.
.PHONY: help check quick test coverage bridge-test build flash design simulate fuzz device record clean
help:
	@echo "make check        everything a change has to pass (builds the firmware)"
	@echo "make quick        the same without the firmware build"
	@echo "make test         the logic tests, with the memory checks on"
	@echo "make coverage     how much of the code the tests run"
	@echo "make bridge-test  the computer side and the tools"
	@echo "make build        the firmware, warnings as errors"
	@echo "make flash        build and install on a Core2 over USB (the screen freezes for a minute or two)"
	@echo "make fuzz         a minute of messages no computer would send, given to the firmware"
	@echo "make device       press every key of the Owly on USB (stop the bridge first; it restarts)"
	@echo "make record       the same, 20 starts and 4 hours of use, written down in docs/records"
	@echo "make design       rewrite design/ from the firmware's own colours and grid"
	@echo "make simulate APP=examples/03-move.lua"
check:
	python3 tools/check.py
quick:
	python3 tools/check.py --quick
test:
	sh firmware/test/run.sh
coverage:
	python3 tools/coverage.py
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
fuzz:
	python3 test/fuzz/run.py
device:
	python3 -m unittest discover -v -s test/device
record:
	python3 tools/record.py
clean:
	cd firmware && pio run -e core2 -t clean
