# ESP-IDF experiments with esp32

Small programs I have written to test ESP-IDF and FreeRTOS features and to add
devices to the ESP32. I have used them as building
blocks for my larger projects, such as the PC monitor and the
tilt-controlled drone simulator.

## Experiments

| Folder | feature |
|---|---|
| `1st_initial_test` | First ESP-IDF project; creates a FreeRTOS task |
| `wifi_test` | wifi in station mode |
| `wifi_access_point_mode` | wifi in access point mode |
| `my_first_web_server` | HTTP server in station mode |
| `my_first_web_socket` | WebSocket server in access-point mode, with a FreeRTOS task for sending data |
| `I2C_with_mpu_6050` | Reading the MPU-6050 accelerometer and gyroscope |
| `mpu_calibration_code` | Calibrating the MPU-6050 offsets |
| `oled_display` | I2C OLED display |

## Hardware
ESP32 dev board, MPU-6050, 128x64 I2C OLED.

## Build
Each folder is a separate ESP-IDF project. 
Run `idf.py build flash monitor` inside it.

## What I learned
- Creating FreeRTOS tasks in ESP-IDF
- I2C communication with the new `i2c_master` driver
- Running an HTTP and a WebSocket server on the ESP32
