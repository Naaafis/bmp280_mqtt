#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <chrono>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <cstdlib>
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef __linux__
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#define I2C_AVAILABLE 1
#elif defined(__APPLE__)
// macOS doesn't have Linux I2C interface
// For testing, we'll use mock data
#define I2C_AVAILABLE 0
#else
#define I2C_AVAILABLE 0
#endif

// MQTT includes (using Paho MQTT C++ client)
#include <mqtt/async_client.h>

// BMP280 Constants and Enumerations
namespace BMP280Reg {
    constexpr uint8_t I2C_ADDR = 0x76;
    constexpr uint8_t CHIP_ID = 0x58;
    
    // Register address enumerations
    enum class Register : uint8_t {
        // Calibration registers (temperature)
        DIG_T1 = 0x88,
        DIG_T2 = 0x8A,
        DIG_T3 = 0x8C,
        
        // Calibration registers (pressure)
        DIG_P1 = 0x8E,
        DIG_P2 = 0x90,
        DIG_P3 = 0x92,
        DIG_P4 = 0x94,
        DIG_P5 = 0x96,
        DIG_P6 = 0x98,
        DIG_P7 = 0x9A,
        DIG_P8 = 0x9C,
        DIG_P9 = 0x9E,
        
        // Status/Control registers
        CHIPID = 0xD0,
        VERSION = 0xD1,
        SOFTRESET = 0xE0,
        CAL26 = 0xE1,
        CONTROL = 0xF4,
        CONFIG = 0xF5,
        
        // Data registers
        PRESSUREDATA = 0xF7,
        TEMPDATA = 0xFA
    };
    
    // Helper function to convert enum to uint8_t
    inline uint8_t regToByte(Register reg) {
        return static_cast<uint8_t>(reg);
    }
    
    // Arrays for iteration
    constexpr Register TEMP_CALIB_REGISTERS[] = {
        Register::DIG_T1, Register::DIG_T2, Register::DIG_T3
    };
    
    constexpr Register PRESSURE_CALIB_REGISTERS[] = {
        Register::DIG_P1, Register::DIG_P2, Register::DIG_P3,
        Register::DIG_P4, Register::DIG_P5, Register::DIG_P6,
        Register::DIG_P7, Register::DIG_P8, Register::DIG_P9
    };
    
    constexpr Register ALL_CALIB_REGISTERS[] = {
        Register::DIG_T1, Register::DIG_T2, Register::DIG_T3,
        Register::DIG_P1, Register::DIG_P2, Register::DIG_P3,
        Register::DIG_P4, Register::DIG_P5, Register::DIG_P6,
        Register::DIG_P7, Register::DIG_P8, Register::DIG_P9
    };
    
    constexpr Register CONTROL_REGISTERS[] = {
        Register::CHIPID, Register::VERSION, Register::SOFTRESET,
        Register::CAL26, Register::CONTROL, Register::CONFIG
    };
    
    constexpr Register DATA_REGISTERS[] = {
        Register::PRESSUREDATA, Register::TEMPDATA
    };
    
    // Count constants
    constexpr size_t NUM_TEMP_CALIB = sizeof(TEMP_CALIB_REGISTERS) / sizeof(TEMP_CALIB_REGISTERS[0]);
    constexpr size_t NUM_PRESSURE_CALIB = sizeof(PRESSURE_CALIB_REGISTERS) / sizeof(PRESSURE_CALIB_REGISTERS[0]);
    constexpr size_t NUM_ALL_CALIB = sizeof(ALL_CALIB_REGISTERS) / sizeof(ALL_CALIB_REGISTERS[0]);
    constexpr size_t NUM_CONTROL = sizeof(CONTROL_REGISTERS) / sizeof(CONTROL_REGISTERS[0]);
    constexpr size_t NUM_DATA = sizeof(DATA_REGISTERS) / sizeof(DATA_REGISTERS[0]);
}

class BMP280 {
private:
    int i2c_fd;
    int16_t dig_T1;
    int16_t dig_T2;
    int16_t dig_T3;
    uint16_t dig_P1;
    int16_t dig_P2;
    int16_t dig_P3;
    int16_t dig_P4;
    int16_t dig_P5;
    int16_t dig_P6;
    int16_t dig_P7;
    int16_t dig_P8;
    int16_t dig_P9;
    int32_t t_fine;

    uint8_t readRegister(BMP280Reg::Register reg) {
        uint8_t reg_byte = BMP280Reg::regToByte(reg);
        uint8_t data;
        if (write(i2c_fd, &reg_byte, 1) != 1) {
            std::cerr << "Failed to write register address" << std::endl;
            return 0;
        }
        if (read(i2c_fd, &data, 1) != 1) {
            std::cerr << "Failed to read register" << std::endl;
            return 0;
        }
        return data;
    }

    void writeRegister(BMP280Reg::Register reg, uint8_t value) {
        uint8_t reg_byte = BMP280Reg::regToByte(reg);
        uint8_t data[2] = {reg_byte, value};
        if (write(i2c_fd, data, 2) != 2) {
            std::cerr << "Failed to write register" << std::endl;
        }
    }

    void readCalibrationData() {
        // Read temperature calibration data using loop
        int16_t* temp_calib[] = {&dig_T1, &dig_T2, &dig_T3};
        for (size_t i = 0; i < BMP280Reg::NUM_TEMP_CALIB; ++i) {
            BMP280Reg::Register reg = BMP280Reg::TEMP_CALIB_REGISTERS[i];
            uint8_t reg_byte = BMP280Reg::regToByte(reg);
            *temp_calib[i] = (readRegister(static_cast<BMP280Reg::Register>(reg_byte + 1)) << 8) 
                          | readRegister(reg);
        }
        
        // Read pressure calibration data using loop
        // P1 is uint16_t, others are int16_t
        BMP280Reg::Register reg_p1 = BMP280Reg::PRESSURE_CALIB_REGISTERS[0];
        uint8_t reg_p1_byte = BMP280Reg::regToByte(reg_p1);
        dig_P1 = (readRegister(static_cast<BMP280Reg::Register>(reg_p1_byte + 1)) << 8) 
               | readRegister(reg_p1);
        
        int16_t* pressure_calib[] = {&dig_P2, &dig_P3, &dig_P4, &dig_P5, &dig_P6, 
                                     &dig_P7, &dig_P8, &dig_P9};
        for (size_t i = 1; i < BMP280Reg::NUM_PRESSURE_CALIB; ++i) {
            BMP280Reg::Register reg = BMP280Reg::PRESSURE_CALIB_REGISTERS[i];
            uint8_t reg_byte = BMP280Reg::regToByte(reg);
            *pressure_calib[i-1] = (readRegister(static_cast<BMP280Reg::Register>(reg_byte + 1)) << 8) 
                                 | readRegister(reg);
        }
    }

    float compensateTemperature(int32_t adc_T) {
        int32_t var1, var2;
        var1 = ((((adc_T >> 3) - ((int32_t)dig_T1 << 1))) * ((int32_t)dig_T2)) >> 11;
        var2 = (((((adc_T >> 4) - ((int32_t)dig_T1)) * ((adc_T >> 4) - ((int32_t)dig_T1))) >> 12) * ((int32_t)dig_T3)) >> 14;
        t_fine = var1 + var2;
        return ((t_fine * 5 + 128) >> 8) / 100.0;
    }

    float compensatePressure(int32_t adc_P) {
        int64_t var1, var2, p;
        var1 = ((int64_t)t_fine) - 128000;
        var2 = var1 * var1 * (int64_t)dig_P6;
        var2 = var2 + ((var1 * (int64_t)dig_P5) << 17);
        var2 = var2 + (((int64_t)dig_P4) << 35);
        var1 = ((var1 * var1 * (int64_t)dig_P3) >> 8) + ((var1 * (int64_t)dig_P2) << 12);
        var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dig_P1) >> 33;
        if (var1 == 0) {
            return 0;
        }
        p = 1048576 - adc_P;
        p = (((p << 31) - var2) * 3125) / var1;
        var1 = (((int64_t)dig_P9) * (p >> 13) * (p >> 13)) >> 25;
        var2 = (((int64_t)dig_P8) * p) >> 19;
        p = ((p + var1 + var2) >> 8) + (((int64_t)dig_P7) << 4);
        return (float)p / 256.0;
    }

public:
    BMP280(const std::string& i2c_device = "/dev/i2c-1") {
#if I2C_AVAILABLE
        i2c_fd = open(i2c_device.c_str(), O_RDWR);
        if (i2c_fd < 0) {
            std::cerr << "Failed to open I2C device: " << i2c_device << std::endl;
            return;
        }

        if (ioctl(i2c_fd, I2C_SLAVE, BMP280Reg::I2C_ADDR) < 0) {
            std::cerr << "Failed to set I2C slave address" << std::endl;
            close(i2c_fd);
            return;
        }

        // Check chip ID
        uint8_t chip_id = readRegister(BMP280Reg::Register::CHIPID);
        if (chip_id != BMP280Reg::CHIP_ID) {
            std::cerr << "Invalid chip ID: " << (int)chip_id << std::endl;
            close(i2c_fd);
            return;
        }

        // Reset
        writeRegister(BMP280Reg::Register::SOFTRESET, 0xB6);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));

        // Read calibration data
        readCalibrationData();

        // Configure: Normal mode, temperature and pressure oversampling x1
        writeRegister(BMP280Reg::Register::CONTROL, 0x27);
        // Standby time 1000ms, filter off
        writeRegister(BMP280Reg::Register::CONFIG, 0xA0);
#else
        i2c_fd = -1;
        std::cerr << "Warning: I2C not available on this platform. Using mock data." << std::endl;
        // Initialize with default calibration values for mock mode
        dig_T1 = 27504;
        dig_T2 = 26435;
        dig_T3 = -1000;
        dig_P1 = 36477;
        dig_P2 = -10685;
        dig_P3 = 3024;
        dig_P4 = 2855;
        dig_P5 = 140;
        dig_P6 = -7;
        dig_P7 = 15500;
        dig_P8 = -14600;
        dig_P9 = 6000;
#endif
    }

    ~BMP280() {
        if (i2c_fd >= 0) {
            close(i2c_fd);
        }
    }

    bool readData(float& temperature, float& pressure) {
#if I2C_AVAILABLE
        if (i2c_fd < 0) {
            return false;
        }

        // Read pressure and temperature data
        uint8_t data[6];
        uint8_t reg = BMP280Reg::regToByte(BMP280Reg::Register::PRESSUREDATA);
        if (write(i2c_fd, &reg, 1) != 1) {
            return false;
        }
        if (read(i2c_fd, data, 6) != 6) {
            return false;
        }

        int32_t adc_P = (data[0] << 12) | (data[1] << 4) | (data[2] >> 4);
        int32_t adc_T = (data[3] << 12) | (data[4] << 4) | (data[5] >> 4);

        temperature = compensateTemperature(adc_T);
        pressure = compensatePressure(adc_P) / 100.0; // Convert to hPa

        return true;
#else
        // Mock data for testing on non-Linux platforms
        static float mock_temp = 22.5f;
        static float mock_pressure = 1013.25f;
        mock_temp += 0.1f * ((rand() % 21) - 10) / 10.0f; // Small random variation
        mock_pressure += 0.1f * ((rand() % 21) - 10) / 10.0f;
        temperature = mock_temp;
        pressure = mock_pressure;
        return true;
#endif
    }
};

// HC-SR04 Ultrasonic Sensor Class
class HCSR04 {
private:
    int triggerPin;
    int echoPin;
    bool initialized;
    
    // GPIO control functions
    bool exportGPIO(int pin) {
#ifdef __linux__
        std::ofstream exportFile("/sys/class/gpio/export");
        if (!exportFile.is_open()) return false;
        exportFile << pin;
        exportFile.close();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return true;
#else
        return true; // Mock mode
#endif
    }
    
    bool setGPIODirection(int pin, const std::string& direction) {
#ifdef __linux__
        std::string path = "/sys/class/gpio/gpio" + std::to_string(pin) + "/direction";
        std::ofstream dirFile(path);
        if (!dirFile.is_open()) return false;
        dirFile << direction;
        dirFile.close();
        return true;
#else
        return true; // Mock mode
#endif
    }
    
    bool writeGPIO(int pin, int value) {
#ifdef __linux__
        std::string path = "/sys/class/gpio/gpio" + std::to_string(pin) + "/value";
        std::ofstream valueFile(path);
        if (!valueFile.is_open()) return false;
        valueFile << value;
        valueFile.close();
        return true;
#else
        return true; // Mock mode
#endif
    }
    
    int readGPIO(int pin) {
#ifdef __linux__
        std::string path = "/sys/class/gpio/gpio" + std::to_string(pin) + "/value";
        std::ifstream valueFile(path);
        if (!valueFile.is_open()) return -1;
        int value;
        valueFile >> value;
        return value;
#else
        return 0; // Mock mode
#endif
    }
    
    void delayMicroseconds(long microseconds) {
        std::this_thread::sleep_for(std::chrono::microseconds(microseconds));
    }

public:
    HCSR04(int triggerPin, int echoPin) 
        : triggerPin(triggerPin), echoPin(echoPin), initialized(false) {
#ifdef __linux__
        // Export GPIO pins
        if (exportGPIO(triggerPin) && exportGPIO(echoPin)) {
            // Set directions
            if (setGPIODirection(triggerPin, "out") && 
                setGPIODirection(echoPin, "in")) {
                initialized = true;
            }
        }
        if (!initialized) {
            std::cerr << "Warning: Failed to initialize GPIO pins. Using mock data." << std::endl;
        }
#else
        initialized = false;
        std::cerr << "Warning: GPIO not available on this platform. Using mock data." << std::endl;
#endif
    }
    
    ~HCSR04() {
        // GPIO cleanup would go here if needed
    }
    
    // Read distance in centimeters
    float readDistance() {
        if (!initialized) {
            // Mock data for testing
            static float mock_distance = 50.0f;
            mock_distance += (rand() % 21 - 10) * 0.5f; // Random variation
            if (mock_distance < 2.0f) mock_distance = 2.0f;
            if (mock_distance > 400.0f) mock_distance = 400.0f;
            return mock_distance;
        }
        
#ifdef __linux__
        // Send trigger pulse
        writeGPIO(triggerPin, 0);
        delayMicroseconds(2);
        writeGPIO(triggerPin, 1);
        delayMicroseconds(10);
        writeGPIO(triggerPin, 0);
        
        // Wait for echo to go high
        auto start = std::chrono::high_resolution_clock::now();
        auto timeout = start + std::chrono::milliseconds(30);
        while (readGPIO(echoPin) == 0) {
            if (std::chrono::high_resolution_clock::now() > timeout) {
                return -1; // Timeout
            }
        }
        
        // Measure echo pulse duration
        auto echoStart = std::chrono::high_resolution_clock::now();
        timeout = echoStart + std::chrono::milliseconds(30);
        while (readGPIO(echoPin) == 1) {
            if (std::chrono::high_resolution_clock::now() > timeout) {
                return -1; // Timeout
            }
        }
        auto echoEnd = std::chrono::high_resolution_clock::now();
        
        // Calculate distance (speed of sound = 34300 cm/s)
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
            echoEnd - echoStart).count();
        float distance = (duration * 0.0343f) / 2.0f; // Divide by 2 for round trip
        
        // HC-SR04 range: 2cm to 400cm
        if (distance < 2.0f || distance > 400.0f) {
            return -1; // Out of range
        }
        
        return distance;
#else
        return -1;
#endif
    }
    
    bool isInitialized() const {
        return initialized;
    }
};

// Wind Measurement using two HC-SR04 sensors
class WindSensor {
private:
    HCSR04 sensor1;  // Primary sensor (e.g., North-South)
    HCSR04 sensor2;  // Secondary sensor (e.g., East-West, 90 degrees offset)
    float baselineDistance1;  // Calibrated baseline distance for sensor 1
    float baselineDistance2;  // Calibrated baseline distance for sensor 2
    float sensorAngle;        // Angle between sensors in degrees (typically 90)
    
    // Calibrate sensors to establish baseline (should be done in still air)
    void calibrate() {
        const int numSamples = 10;
        float sum1 = 0, sum2 = 0;
        
        for (int i = 0; i < numSamples; i++) {
            float d1 = sensor1.readDistance();
            float d2 = sensor2.readDistance();
            if (d1 > 0) sum1 += d1;
            if (d2 > 0) sum2 += d2;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        
        baselineDistance1 = sum1 / numSamples;
        baselineDistance2 = sum2 / numSamples;
        
        std::cout << "Wind sensor calibrated. Baseline distances: " 
                  << baselineDistance1 << "cm, " << baselineDistance2 << "cm" << std::endl;
    }

public:
    WindSensor(int triggerPin1, int echoPin1, int triggerPin2, int echoPin2, 
               float sensorAngleDeg = 90.0f)
        : sensor1(triggerPin1, echoPin1), 
          sensor2(triggerPin2, echoPin2),
          baselineDistance1(0), 
          baselineDistance2(0),
          sensorAngle(sensorAngleDeg) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Allow GPIO to settle
        calibrate();
    }
    
    // Read wind speed and direction
    // Returns true if successful, false otherwise
    bool readWind(float& windSpeed, float& windDirection) {
        // Take multiple samples for averaging
        const int numSamples = 5;
        float sum1 = 0, sum2 = 0;
        int validSamples1 = 0, validSamples2 = 0;
        
        for (int i = 0; i < numSamples; i++) {
            float d1 = sensor1.readDistance();
            float d2 = sensor2.readDistance();
            
            if (d1 > 0) {
                sum1 += d1;
                validSamples1++;
            }
            if (d2 > 0) {
                sum2 += d2;
                validSamples2++;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        if (validSamples1 == 0 || validSamples2 == 0) {
            return false;
        }
        
        float avgDistance1 = sum1 / validSamples1;
        float avgDistance2 = sum2 / validSamples2;
        
        // Calculate deviation from baseline (wind affects ultrasonic propagation)
        float deviation1 = avgDistance1 - baselineDistance1;
        float deviation2 = avgDistance2 - baselineDistance2;
        
        // Wind speed estimation based on deviation magnitude
        // This is a simplified model - actual calibration would be needed
        float magnitude = sqrt(deviation1 * deviation1 + deviation2 * deviation2);
        windSpeed = magnitude * 0.5f; // Scale factor (needs calibration)
        
        // Clamp wind speed to reasonable range (0-50 m/s)
        if (windSpeed < 0) windSpeed = 0;
        if (windSpeed > 50) windSpeed = 50;
        
        // Calculate wind direction using atan2
        // Convert to degrees (0-360, where 0 is North, 90 is East)
        float angleRad = atan2(deviation2, deviation1);
        windDirection = angleRad * 180.0f / M_PI;
        
        // Normalize to 0-360 range
        if (windDirection < 0) windDirection += 360.0f;
        
        return true;
    }
    
    // Recalibrate baseline (useful if sensor position changes)
    void recalibrate() {
        calibrate();
    }
};

class AWSIoTClient {
private:
    mqtt::async_client* client;
    mqtt::connect_options connOpts;
    std::string endpoint;
    std::string clientId;
    std::string topic;

public:
    AWSIoTClient(const std::string& endpoint, const std::string& clientId, 
                 const std::string& rootCA, const std::string& cert, const std::string& key,
                 const std::string& topic) 
        : endpoint(endpoint), clientId(clientId), topic(topic) {
        
        std::string serverURI = "ssl://" + endpoint + ":8883";
        client = new mqtt::async_client(serverURI, clientId);

        // Set SSL/TLS options
        auto sslopts = mqtt::ssl_options_builder()
            .trust_store(rootCA)
            .key_store(cert)
            .private_key(key)
            .error_handler([](const std::string& msg) {
                std::cerr << "SSL Error: " << msg << std::endl;
            })
            .finalize();

        connOpts = mqtt::connect_options_builder()
            .ssl(sslopts)
            .clean_session(true)
            .finalize();

        // Set callbacks
        client->set_connection_lost_handler([](const std::string& cause) {
            std::cerr << "Connection lost: " << cause << std::endl;
        });

        client->set_connected_handler([this](const std::string& cause) {
            std::cout << "Connected to AWS IoT Core" << std::endl;
        });
    }

    ~AWSIoTClient() {
        if (client) {
            if (client->is_connected()) {
                client->disconnect()->wait();
            }
            delete client;
        }
    }

    bool connect() {
        try {
            mqtt::token_ptr conntok = client->connect(connOpts);
            conntok->wait();
            return client->is_connected();
        } catch (const mqtt::exception& exc) {
            std::cerr << "Connection error: " << exc.what() << std::endl;
            return false;
        }
    }

    bool publish(const std::string& payload) {
        if (!client->is_connected()) {
            std::cerr << "Not connected to AWS IoT Core" << std::endl;
            return false;
        }

        try {
            auto msg = mqtt::make_message(topic, payload);
            msg->set_qos(1);
            client->publish(msg)->wait();
            return true;
        } catch (const mqtt::exception& exc) {
            std::cerr << "Publish error: " << exc.what() << std::endl;
            return false;
        }
    }

    void disconnect() {
        if (client && client->is_connected()) {
            client->disconnect()->wait();
        }
    }
};

std::string createJSONPayload(float temperature, float pressure, float windSpeed, 
                              float windDirection, const std::string& deviceId) {
    return "{\"deviceId\":\"" + deviceId + "\","
           "\"timestamp\":" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count()) + ","
           "\"temperature\":" + std::to_string(temperature) + ","
           "\"pressure\":" + std::to_string(pressure) + ","
           "\"windSpeed\":" + std::to_string(windSpeed) + ","
           "\"windDirection\":" + std::to_string(windDirection) + "}";
}

int main(int argc, char* argv[]) {
    // Configuration - should be loaded from config file or environment variables
    std::string awsEndpoint = "your-endpoint.iot.region.amazonaws.com";
    std::string clientId = "bmp280-sensor-001";
    std::string rootCA = "certs/AmazonRootCA1.pem";
    std::string cert = "certs/certificate.pem.crt";
    std::string key = "certs/private.pem.key";
    std::string topic = "sensors/bmp280/data";
    std::string i2cDevice = "/dev/i2c-1";
    int publishInterval = 5; // seconds
    
    // Wind sensor GPIO pins (default for Raspberry Pi)
    int windTrigger1 = 18;  // GPIO pin for sensor 1 trigger
    int windEcho1 = 24;      // GPIO pin for sensor 1 echo
    int windTrigger2 = 23;   // GPIO pin for sensor 2 trigger
    int windEcho2 = 25;      // GPIO pin for sensor 2 echo
    bool enableWindSensor = true;

    // Parse command line arguments
    if (argc > 1) {
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            if (arg == "--endpoint" && i + 1 < argc) {
                awsEndpoint = argv[++i];
            } else if (arg == "--client-id" && i + 1 < argc) {
                clientId = argv[++i];
            } else if (arg == "--root-ca" && i + 1 < argc) {
                rootCA = argv[++i];
            } else if (arg == "--cert" && i + 1 < argc) {
                cert = argv[++i];
            } else if (arg == "--key" && i + 1 < argc) {
                key = argv[++i];
            } else if (arg == "--topic" && i + 1 < argc) {
                topic = argv[++i];
            } else if (arg == "--i2c-device" && i + 1 < argc) {
                i2cDevice = argv[++i];
            } else if (arg == "--interval" && i + 1 < argc) {
                publishInterval = std::stoi(argv[++i]);
            } else if (arg == "--wind-trigger1" && i + 1 < argc) {
                windTrigger1 = std::stoi(argv[++i]);
            } else if (arg == "--wind-echo1" && i + 1 < argc) {
                windEcho1 = std::stoi(argv[++i]);
            } else if (arg == "--wind-trigger2" && i + 1 < argc) {
                windTrigger2 = std::stoi(argv[++i]);
            } else if (arg == "--wind-echo2" && i + 1 < argc) {
                windEcho2 = std::stoi(argv[++i]);
            } else if (arg == "--no-wind") {
                enableWindSensor = false;
            } else if (arg == "--help") {
                std::cout << "Usage: " << argv[0] << " [options]\n"
                          << "Options:\n"
                          << "  --endpoint <endpoint>    AWS IoT endpoint\n"
                          << "  --client-id <id>         Client ID\n"
                          << "  --root-ca <path>         Root CA certificate path\n"
                          << "  --cert <path>            Device certificate path\n"
                          << "  --key <path>             Private key path\n"
                          << "  --topic <topic>          MQTT topic\n"
                          << "  --i2c-device <device>    I2C device path\n"
                          << "  --interval <seconds>     Publish interval\n"
                          << "  --wind-trigger1 <pin>    GPIO pin for wind sensor 1 trigger (default: 18)\n"
                          << "  --wind-echo1 <pin>       GPIO pin for wind sensor 1 echo (default: 24)\n"
                          << "  --wind-trigger2 <pin>    GPIO pin for wind sensor 2 trigger (default: 23)\n"
                          << "  --wind-echo2 <pin>        GPIO pin for wind sensor 2 echo (default: 25)\n"
                          << "  --no-wind                Disable wind sensor\n"
                          << "  --help                   Show this help\n";
                return 0;
            }
        }
    }

    std::cout << "Initializing BMP280 sensor..." << std::endl;
    BMP280 sensor(i2cDevice);

    // Initialize wind sensor if enabled
    WindSensor* windSensor = nullptr;
    if (enableWindSensor) {
        std::cout << "Initializing wind sensors (HC-SR04)..." << std::endl;
        std::cout << "  Sensor 1: Trigger=" << windTrigger1 << ", Echo=" << windEcho1 << std::endl;
        std::cout << "  Sensor 2: Trigger=" << windTrigger2 << ", Echo=" << windEcho2 << std::endl;
        try {
            windSensor = new WindSensor(windTrigger1, windEcho1, windTrigger2, windEcho2);
        } catch (const std::exception& e) {
            std::cerr << "Warning: Failed to initialize wind sensor: " << e.what() << std::endl;
            std::cerr << "Continuing without wind sensor..." << std::endl;
            windSensor = nullptr;
        }
    } else {
        std::cout << "Wind sensor disabled" << std::endl;
    }

    std::cout << "Connecting to AWS IoT Core..." << std::endl;
    AWSIoTClient mqttClient(awsEndpoint, clientId, rootCA, cert, key, topic);

    if (!mqttClient.connect()) {
        std::cerr << "Failed to connect to AWS IoT Core" << std::endl;
        if (windSensor) delete windSensor;
        return 1;
    }

    std::cout << "Starting sensor data publishing loop..." << std::endl;
    std::cout << "Publishing to topic: " << topic << std::endl;
    std::cout << "Interval: " << publishInterval << " seconds" << std::endl;

    while (true) {
        float temperature, pressure;
        float windSpeed = 0.0f;
        float windDirection = 0.0f;
        bool windDataValid = false;
        
        // Read BMP280 sensor data
        if (sensor.readData(temperature, pressure)) {
            // Read wind sensor data if available
            if (windSensor) {
                windDataValid = windSensor->readWind(windSpeed, windDirection);
            }
            
            std::string payload = createJSONPayload(temperature, pressure, windSpeed, 
                                                   windDirection, clientId);
            std::cout << "Temperature: " << temperature << " °C, "
                      << "Pressure: " << pressure << " hPa";
            if (windDataValid) {
                std::cout << ", Wind: " << windSpeed << " m/s @ " 
                          << windDirection << "°";
            }
            std::cout << std::endl;

            if (mqttClient.publish(payload)) {
                std::cout << "Published successfully" << std::endl;
            } else {
                std::cerr << "Failed to publish data" << std::endl;
            }
        } else {
            std::cerr << "Failed to read sensor data" << std::endl;
        }

        std::this_thread::sleep_for(std::chrono::seconds(publishInterval));
    }

    if (windSensor) delete windSensor;

    mqttClient.disconnect();
    return 0;
}

