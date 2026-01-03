#ifndef HOTBOX_H
#define HOTBOX_H

#define NUM_FRAME_COLS (32)
#define NUM_FRAME_ROWS (24)

#include <Adafruit_MLX90640.h>
#include <FlexCAN_T4.h>

class HotBox {
    private:
        int wheel;
        Adafruit_MLX90640 mlx;
        float frame[NUM_FRAME_COLS*NUM_FRAME_ROWS]; // Full buffer frame for the temperatures
        int waitTime = 500; //Assuming 2hz
        int lastCheck = 0;

        float innerTemp = 0;
        float midTemp = 0;
        float outerTemp = 0;
        int camNum = 0;

        FlexCAN_T4<CAN2, RX_SIZE_256, TX_SIZE_16>* can;
        CAN_message_t msg; // msg.buf has 8 bytes of uint8_t data

        /* Checks if waitTime has passed between readings */
        bool readyToCheck();

        /* Prints a 4x4 downsampled version of the middle 1/2 of the frame. For testing. */
        void printTemps();

        /* Calculates the average temperature of the inner, outer, and middle slices */
        void calculateTemps();

        /* Sends readings packaged into 2 byte inner, middle, outer temps over CAN */
        void sendCAN();

    public:
        HotBox();
        HotBox(int inWheel);

        void start(FlexCAN_T4<CAN2, RX_SIZE_256, TX_SIZE_16>* canIn, int camNum);

        void readValues();
};

#endif