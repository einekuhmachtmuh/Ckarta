# Compatibility entry points. All build logic and source selection live in scripts/build.sh.
.PHONY: all debug release test clean

all: debug

debug:
	bash scripts/build.sh debug

test:
	bash scripts/build.sh debug

release:
	bash scripts/build.sh release

clean:
	bash scripts/build.sh clean
