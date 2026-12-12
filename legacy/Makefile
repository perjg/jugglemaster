.PHONY: default aajm jmqt clean

default:
	@echo Please use "\"make {target}\"" where target can be any of:
	@echo aajm, jmqt
	@echo
	@echo When built, binaries should be in the bin dir

aajm:
	$(MAKE) -C aajm
	mkdir -p ./bin
	cp aajm/aajm aajm/aajm-remote ./bin

jmqt:
	$(MAKE) -C jmqt
	mkdir -p ./bin
	cp jmqt/jmqt ./bin

clean:
	$(MAKE) -C aajm clean
	$(MAKE) -C jmqt clean
	rm -rf bin
