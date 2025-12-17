# BMP280 Sensor to AWS IoT Core MQTT Publisher

This C++ application reads temperature and pressure data from a BMP280 sensor via I2C and publishes it to AWS IoT Core using MQTT.

## Prerequisites

### Hardware
- BMP280 sensor module
- Raspberry Pi or Linux-based system with I2C support
- I2C connection between BMP280 and your device

### Software Dependencies
- C++17 compatible compiler (g++ or clang++)
- CMake (version 3.10 or higher)
- Paho MQTT C++ Client Library
- Linux I2C development libraries

### AWS IoT Core Setup
1. Create an AWS IoT Thing in the AWS IoT Console
2. Download the following certificates:
   - Root CA certificate (Amazon Root CA 1)
   - Device certificate
   - Private key
3. Create an IoT Policy that allows your device to connect and publish

## Installation

### 1. Install System Dependencies

On Ubuntu/Debian:
```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libpaho-mqttpp3-dev libpaho-mqttpp3-1 libssl-dev
```

On Raspberry Pi:
```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libpaho-mqttpp3-dev libpaho-mqttpp3-1 libssl-dev
```

### 2. Enable I2C (if not already enabled)

On Raspberry Pi:
```bash
sudo raspi-config
# Navigate to Interface Options > I2C > Enable
```

### 3. Build the Project

```bash
mkdir build
cd build
cmake ..
make
```

### 4. Set Up Certificates

Create a `certs` directory and place your AWS IoT certificates there:
```
certs/
├── AmazonRootCA1.pem
├── certificate.pem.crt
└── private.pem.key
```

## Usage

### Basic Usage

```bash
./bmp280_mqtt \
  --endpoint your-endpoint.iot.us-east-1.amazonaws.com \
  --client-id bmp280-sensor-001 \
  --root-ca ../certs/AmazonRootCA1.pem \
  --cert ../certs/certificate.pem.crt \
  --key ../certs/private.pem.key \
  --topic sensors/bmp280/data \
  --interval 5
```

### Command Line Options

- `--endpoint`: AWS IoT Core endpoint (required)
- `--client-id`: Unique client identifier (required)
- `--root-ca`: Path to Root CA certificate (required)
- `--cert`: Path to device certificate (required)
- `--key`: Path to private key (required)
- `--topic`: MQTT topic to publish to (default: `sensors/bmp280/data`)
- `--i2c-device`: I2C device path (default: `/dev/i2c-1`)
- `--interval`: Publishing interval in seconds (default: 5)
- `--help`: Show help message

### Example

```bash
./bmp280_mqtt \
  --endpoint a1b2c3d4e5f6g7.iot.us-west-2.amazonaws.com \
  --client-id my-bmp280-sensor \
  --root-ca certs/AmazonRootCA1.pem \
  --cert certs/certificate.pem.crt \
  --key certs/private.pem.key \
  --topic sensors/bmp280/data \
  --interval 10
```

## AWS IoT Policy Example

Your device needs a policy that allows it to connect and publish. Here's an example policy:

```json
{
  "Version": "2012-10-17",
  "Statement": [
    {
      "Effect": "Allow",
      "Action": [
        "iot:Connect"
      ],
      "Resource": "arn:aws:iot:REGION:ACCOUNT_ID:client/YOUR_CLIENT_ID"
    },
    {
      "Effect": "Allow",
      "Action": [
        "iot:Publish"
      ],
      "Resource": "arn:aws:iot:REGION:ACCOUNT_ID:topic/sensors/bmp280/*"
    }
  ]
}
```

## Output Format

The application publishes JSON messages in the following format:

```json
{
  "deviceId": "bmp280-sensor-001",
  "timestamp": 1234567890123,
  "temperature": 25.5,
  "pressure": 1013.25
}
```

## Troubleshooting

### I2C Issues
- Verify I2C is enabled: `lsmod | grep i2c`
- Check if device is detected: `i2cdetect -y 1`
- Ensure BMP280 is connected to the correct I2C bus
- Verify I2C address (default is 0x76, can be 0x77 if SDO is high)

### MQTT Connection Issues
- Verify certificate paths are correct
- Check AWS IoT endpoint URL
- Ensure device certificate is activated in AWS IoT Console
- Verify IoT Policy allows connect and publish actions
- Check network connectivity to AWS IoT Core

### Build Issues
- Ensure all dependencies are installed
- Check CMake version: `cmake --version`
- Verify Paho MQTT C++ library is installed: `pkg-config --modversion paho-mqttpp3`

## License

This project is provided as-is for educational and development purposes.

