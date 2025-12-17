cmake_minimum_required(VERSION 3.14)
project(BMP280_MQTT)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Try to find Paho MQTT C++ library
find_package(PahoMqttCpp QUIET)

# If not found, try pkg-config
if(NOT PahoMqttCpp_FOUND)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PAHO_MQTTCPP QUIET paho-mqttpp3)
        if(PAHO_MQTTCPP_FOUND)
            set(PahoMqttCpp_FOUND TRUE)
        endif()
    endif()
endif()

# If still not found, try to use locally built libraries
if(NOT PahoMqttCpp_FOUND AND NOT PAHO_MQTTCPP_FOUND)
    set(DEPS_DIR ${CMAKE_SOURCE_DIR}/deps)
    
    # Check if we have locally built libraries
    set(PAHO_MQTT_C_LIB_A ${DEPS_DIR}/paho.mqtt.c/build/src/libpaho-mqtt3a.a)
    set(PAHO_MQTT_C_LIB_C ${DEPS_DIR}/paho.mqtt.c/build/src/libpaho-mqtt3c.a)
    set(PAHO_MQTTCPP_LIB ${DEPS_DIR}/paho.mqtt.cpp/build/src/libpaho-mqttpp3.a)
    
    if(EXISTS ${PAHO_MQTTCPP_LIB} AND EXISTS ${PAHO_MQTT_C_LIB_A})
        set(PAHO_MQTTCPP_INCLUDE_DIRS 
            ${DEPS_DIR}/paho.mqtt.cpp/src
            ${DEPS_DIR}/paho.mqtt.c/src
        )
        set(PAHO_MQTTCPP_LIBRARIES 
            ${PAHO_MQTTCPP_LIB}
            ${PAHO_MQTT_C_LIB_A}
            ${PAHO_MQTT_C_LIB_C}
        )
        message(STATUS "Using locally built Paho MQTT libraries")
        message(STATUS "  C++ library: ${PAHO_MQTTCPP_LIB}")
        message(STATUS "  C libraries: ${PAHO_MQTT_C_LIB_A}, ${PAHO_MQTT_C_LIB_C}")
    else()
        message(FATAL_ERROR 
            "Paho MQTT C++ library not found!\n"
            "Please build dependencies first:\n"
            "1. Run: ./install_dependencies.sh\n"
            "2. Or manually build from: https://github.com/eclipse/paho.mqtt.cpp\n"
            "Expected libraries:\n"
            "  ${PAHO_MQTTCPP_LIB}\n"
            "  ${PAHO_MQTT_C_LIB_A}"
        )
    endif()
elseif(PahoMqttCpp_FOUND)
    set(PAHO_MQTTCPP_INCLUDE_DIRS ${PahoMqttCpp_INCLUDE_DIRS})
    set(PAHO_MQTTCPP_LIBRARIES ${PahoMqttCpp_LIBRARIES})
elseif(PAHO_MQTTCPP_FOUND)
    # Already set by pkg_check_modules
endif()

# Include directories
include_directories(${PAHO_MQTTCPP_INCLUDE_DIRS})

# Source files
set(SOURCES
    bmp280_mqtt.cpp
)

# Create executable
add_executable(bmp280_mqtt ${SOURCES})

# Find OpenSSL
find_package(OpenSSL REQUIRED)

# Link libraries
target_link_libraries(bmp280_mqtt
    ${PAHO_MQTTCPP_LIBRARIES}
    pthread
    OpenSSL::SSL
    OpenSSL::Crypto
)

# Compiler flags
if(PAHO_MQTTCPP_CFLAGS_OTHER)
    target_compile_options(bmp280_mqtt PRIVATE ${PAHO_MQTTCPP_CFLAGS_OTHER})
endif()

# Platform-specific settings
if(APPLE)
    target_compile_definitions(bmp280_mqtt PRIVATE MQTT_AVAILABLE)
elseif(UNIX)
    target_compile_definitions(bmp280_mqtt PRIVATE MQTT_AVAILABLE)
endif()

