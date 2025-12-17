#!/bin/bash
# Script to install Paho MQTT C and C++ libraries

set -e

echo "Installing Paho MQTT dependencies..."

# Create deps directory
mkdir -p deps
cd deps

# Install C library
if [ ! -d "paho.mqtt.c" ]; then
    echo "Cloning paho.mqtt.c..."
    git clone https://github.com/eclipse/paho.mqtt.c.git
    cd paho.mqtt.c
    git checkout v1.3.12
    mkdir -p build
    cd build
    cmake .. -DPAHO_BUILD_STATIC=ON -DPAHO_BUILD_SHARED=ON
    make -j$(nproc 2>/dev/null || sysctl -n hw.ncpu)
    sudo make install
    cd ../..
fi

# Install C++ library
if [ ! -d "paho.mqtt.cpp" ]; then
    echo "Cloning paho.mqtt.cpp..."
    git clone https://github.com/eclipse/paho.mqtt.cpp.git
    cd paho.mqtt.cpp
    git checkout v1.2.0
    mkdir -p build
    cd build
    cmake .. -DPAHO_BUILD_STATIC=ON -DPAHO_BUILD_SHARED=ON
    make -j$(nproc 2>/dev/null || sysctl -n hw.ncpu)
    sudo make install
    cd ../..
fi

echo "Dependencies installed successfully!"
echo "You may need to run: sudo ldconfig (on Linux) or update library paths"

