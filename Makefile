CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 \
            $(shell pkg-config --cflags gtkmm-3.0) \
            $(shell pkg-config --cflags libusb-1.0)
LDFLAGS  := $(shell pkg-config --libs gtkmm-3.0) \
            $(shell pkg-config --libs libusb-1.0)

TARGET   := rog-kbd-rgb
SRCS     := main.cpp

.PHONY: all clean install-udev

all: $(TARGET)

$(TARGET): $(SRCS) asus_aura.h
	$(CXX) $(CXXFLAGS) -o $@ $(SRCS) $(LDFLAGS)

install-udev:
	sudo cp 99-asus-aura.rules /etc/udev/rules.d/
	sudo udevadm control --reload
	sudo udevadm trigger
	@echo "udev rules installed. Replug the keyboard or reboot."

clean:
	rm -f $(TARGET)
