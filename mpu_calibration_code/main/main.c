#include <stdio.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_system.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/i2c_master.h"


#define SDA GPIO_NUM_21
#define SCL GPIO_NUM_22

#define MPU_ADDRESS 0x68

#define NUM_SAMPLES 1000

static i2c_master_dev_handle_t mpu_handle;


void init_mpu(void)
{
    // -------------------------------
    // I2C BUS CONFIGURATION
    // -------------------------------

    i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = SCL,
        .sda_io_num = SDA,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    i2c_master_bus_handle_t bus_handle;

    ESP_ERROR_CHECK(
        i2c_new_master_bus(
            &bus_config,
            &bus_handle
        )
    );


    // -------------------------------
    // MPU6050 DEVICE CONFIGURATION
    // -------------------------------

    i2c_device_config_t i2c_device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPU_ADDRESS,
        .scl_speed_hz = 400000,
    };

    ESP_ERROR_CHECK(
        i2c_master_bus_add_device(
            bus_handle,
            &i2c_device,
            &mpu_handle
        )
    );


    // -------------------------------
    // WAKE UP MPU6050
    // Register 0x6B = Power Management 1
    // Value 0x00 = wake up
    // -------------------------------

    uint8_t wakeup_cmd[2] = {
        0x6B,
        0x00
    };

    ESP_ERROR_CHECK(
        i2c_master_transmit(
            mpu_handle,
            wakeup_cmd,
            sizeof(wakeup_cmd),
            -1
        )
    );


    // -------------------------------
    // ACCELEROMETER RANGE
    //
    // Register 0x1C
    // 0x00 = ±2g
    // -------------------------------

    uint8_t accel_config[2] = {
        0x1C,
        0x00
    };

    ESP_ERROR_CHECK(
        i2c_master_transmit(
            mpu_handle,
            accel_config,
            sizeof(accel_config),
            -1
        )
    );


    // -------------------------------
    // GYROSCOPE RANGE
    //
    // Register 0x1B
    // 0x00 = ±250 °/s
    //
    // Sensitivity = 131 LSB/(°/s)
    // -------------------------------

    uint8_t gyro_config[2] = {
        0x1B,
        0x00
    };

    ESP_ERROR_CHECK(
        i2c_master_transmit(
            mpu_handle,
            gyro_config,
            sizeof(gyro_config),
            -1
        )
    );

    printf("MPU6050 initialized.\n");
}


void app_main(void)
{
    init_mpu();

    printf("\n");
    printf("========================================\n");
    printf("       MPU6050 GYRO CALIBRATION\n");
    printf("========================================\n");
    printf("\n");

    printf("Keep the MPU6050 COMPLETELY STILL.\n");
    printf("Do not touch or move it during calibration.\n");
    printf("\n");

    printf("Starting calibration in...\n");

    for (int i = 3; i > 0; i--)
    {
        printf("%d...\n", i);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    printf("START!\n\n");


    // --------------------------------
    // Variables for accumulating data
    // --------------------------------

    long long gx_sum = 0;
    long long gy_sum = 0;
    long long gz_sum = 0;


    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        uint8_t reg = 0x43;

        // Gyroscope data:
        //
        // 0x43 - Gyro X high
        // 0x44 - Gyro X low
        // 0x45 - Gyro Y high
        // 0x46 - Gyro Y low
        // 0x47 - Gyro Z high
        // 0x48 - Gyro Z low

        uint8_t data[6];


        esp_err_t ret =
            i2c_master_transmit_receive(
                mpu_handle,
                &reg,
                sizeof(reg),
                data,
                sizeof(data),
                -1
            );


        if (ret == ESP_OK)
        {
            int16_t gx =
                (int16_t)((data[0] << 8) | data[1]);

            int16_t gy =
                (int16_t)((data[2] << 8) | data[3]);

            int16_t gz =
                (int16_t)((data[4] << 8) | data[5]);


            gx_sum += gx;
            gy_sum += gy;
            gz_sum += gz;
        }
        else
        {
            printf("I2C read failed!\n");
        }


        vTaskDelay(pdMS_TO_TICKS(5));
    }


    // --------------------------------
    // Calculate average raw values
    // --------------------------------

    float gx_average =
        (float)gx_sum / NUM_SAMPLES;

    float gy_average =
        (float)gy_sum / NUM_SAMPLES;

    float gz_average =
        (float)gz_sum / NUM_SAMPLES;


    // --------------------------------
    // Convert raw values to °/s
    //
    // ±250 °/s range:
    // 131 LSB/(°/s)
    // --------------------------------

    float gx_offset =
        gx_average / 131.0f;

    float gy_offset =
        gy_average / 131.0f;

    float gz_offset =
        gz_average / 131.0f;


    // --------------------------------
    // Print results
    // --------------------------------

    printf("\n");
    printf("========================================\n");
    printf("       CALIBRATION COMPLETE\n");
    printf("========================================\n");

    printf("\nAverage raw gyro values:\n");

    printf("GX = %.2f\n", gx_average);
    printf("GY = %.2f\n", gy_average);
    printf("GZ = %.2f\n", gz_average);


    printf("\nGyro offsets in deg/s:\n");

    printf("GX offset = %.4f deg/s\n", gx_offset);
    printf("GY offset = %.4f deg/s\n", gy_offset);
    printf("GZ offset = %.4f deg/s\n", gz_offset);


    printf("\nUse these values in your mpu_task():\n\n");

    printf("const float gx_offset = %.4ff;\n", gx_offset);
    printf("const float gy_offset = %.4ff;\n", gy_offset);
    printf("const float gz_offset = %.4ff;\n", gz_offset);


    printf("\nCalibration finished.\n");
}