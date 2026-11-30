CXXFLAGS=-Wall -O3 -g -fno-strict-aliasing
BINARIES=sunlightclock

# Same layout as the other panel clocks. include/ and lib/ are a checkout of
# https://github.com/hzeller/rpi-rgb-led-matrix (headers and the library build).
RGB_INCDIR=include
RGB_LIBDIR=lib
RGB_LIBRARY_NAME=rgbmatrix
RGB_LIBRARY=$(RGB_LIBDIR)/lib$(RGB_LIBRARY_NAME).a
LDFLAGS+=-L$(RGB_LIBDIR) -l$(RGB_LIBRARY_NAME) -lrt -lm -lpthread

all : $(BINARIES)

$(RGB_LIBRARY):
	$(MAKE) -C $(RGB_LIBDIR) HARDWARE_DESC=adafruit-hat

sunlightclock : sunlightclock.o scene.o $(RGB_LIBRARY)
	$(CXX) $(CXXFLAGS) sunlightclock.o scene.o -o $@ $(LDFLAGS)

%.o : %.cc
	$(CXX) -I$(RGB_INCDIR) $(CXXFLAGS) -DADAFRUIT_RGBMATRIX_HAT -c -o $@ $<

# Offline PNG frames. No matrix library and no Pi — used to check the picture.
preview : sunlightclock_preview

sunlightclock_preview : scene.cc dumpframe.cc scene.h
	$(CXX) -Wall -O2 -DSUNLIGHT_OFFLINE -o $@ scene.cc dumpframe.cc -lm

clean:
	rm -f *.o $(BINARIES) sunlightclock_preview
	$(MAKE) -C $(RGB_LIBDIR) clean
