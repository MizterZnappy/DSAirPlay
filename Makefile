SDK = $(DEVKITPRO)
CXX3 = $(DEVKITARM)/bin/arm-none-eabi-g++
PORT = $(SDK)/portlibs/3ds
FLAGS = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -Os -mword-relocations -D__3DS__ -Wall -std=gnu++17 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -I$(SDK)/libctru/include -L$(SDK)/libctru/lib
all: build/DSAirPlay.3dsx build/DSAirPlay.3gx
build/DSAirPlay.3dsx: launcher.cpp cast.hpp discovery.hpp
	$(CXX3) $(FLAGS) -specs=3dsx.specs $< -lctru -o build/app.elf
	smdhtool --create DSAirPlay "Gameplay cast settings" DSAirPlay $(SDK)/libctru/default_icon.png build/app.smdh
	3dsxtool build/app.elf $@ --smdh=build/app.smdh
build/DSAirPlay.3gx: plugin.cpp stream.hpp video.hpp encode.hpp codec.c cast.hpp plugin.plgInfo build/template/3gx.ld
	$(DEVKITARM)/bin/arm-none-eabi-gcc $(filter-out -std=gnu++17 -fno-rtti,$(FLAGS)) -O3 -fno-strict-aliasing -c codec.c -o build/codec-arm.o
	$(CXX3) $(FLAGS) -Ibuild/template/Includes -I$(SDK)/libctrpf/include -I$(PORT)/include -L$(SDK)/libctrpf/lib -L$(PORT)/lib -T build/template/3gx.ld -Wl,--gc-sections,--strip-discarded,--strip-debug $< build/codec-arm.o -lctrpf -lturbojpeg -lctru -o build/plugin.elf
	3gxtool -s build/plugin.elf plugin.plgInfo $@

.PHONY: test
test:
	g++ -std=c++17 -Wall -Wextra -Werror -pthread -Ibuild/tj/src tests.cpp build/testlib/libturbojpeg.a -o build/tests
	timeout 15 build/tests
	gcc -O2 -fno-strict-aliasing -c codec.c -o build/codec.o
	g++ -std=c++17 -Wall -Wextra -Werror video_test.cpp build/codec.o -o build/video-test
	timeout 20 build/video-test
	bash verify-video.sh
