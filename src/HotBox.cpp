#include <HotBox.h>
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_MLX90640.h>
#include <FlexCAN_T4.h>


HotBox::HotBox() {
    wheel = 1;
}

HotBox::HotBox(int inWheel) {
    wheel = inWheel;
}

void HotBox::start(FlexCAN_T4<CAN2, RX_SIZE_256, TX_SIZE_16>* canIn, int camNum) {
    this->camNum = camNum;
    can = canIn; // always assign CAN pointer

    bool cameraFound = false;

    if (camNum == 1) {
        if (mlx.begin(MLX90640_I2CADDR_DEFAULT, &Wire1)) {
            cameraFound = true;
        } else {
            Serial.println("CAMERA NOT FOUND (Cam 1) — continuing without it");
        }
    } else {
        if (mlx.begin(MLX90640_I2CADDR_DEFAULT, &Wire)) {
            cameraFound = true;
        } else {
            Serial.println("CAMERA NOT FOUND (Cam 2) — continuing without it");
        }
    }

    if (cameraFound) {
        mlx.setMode(MLX90640_CHESS);
        mlx.setResolution(MLX90640_ADC_18BIT);
        mlx.setRefreshRate(MLX90640_2_HZ);
        Serial.print("Camera ");
        Serial.print(camNum);
        Serial.println(" initialized successfully.");
    } else {
        Serial.print("Camera ");
        Serial.print(camNum);
        Serial.println(" skipped.");
    }
}

bool HotBox::readyToCheck() {
    return (millis() - lastCheck >= waitTime);
}

void HotBox::readValues() {
    if(!readyToCheck()) {
        return;
    }

    lastCheck = millis();

    if(mlx.getFrame(frame) != 0) {
        Serial.println("FAILED TO GET NEW FRAME");
        return;
    }

    calculateTemps();
    sendCAN();
}

void HotBox::printTemps() {
    if (!readyToCheck()) return;
    lastCheck = millis();

    if (mlx.getFrame(frame) != 0) {
        Serial.println("FAILED TO GET NEW FRAME");
        return;
    }

    Serial.print("Camera ");
    Serial.print(camNum);
    Serial.println(" 4x4 downsampled middle frame (excluding outer 1/4 columns):");

    // Change these to adjust downsampled size
    const int rows = 4;
    const int cols = 4;

    /*  Define middle column range (exclude outer 1/4); 
    *    Can be adjusted to be wider/narrower 
    *   I excluded the outer half because the camera range is wider than the tire width
    */
    const int colLeft = NUM_FRAME_COLS / 4;                // skip left 8 columns
    const int colRight = (NUM_FRAME_COLS / 4) * 3;          // skip right 8 columns
    const int totalCols = colRight - colLeft; // 16 columns remaining

    const float blockRowF = float(NUM_FRAME_ROWS) / rows;       // 24 rows / 4 = 6 rows per block
    const float blockColF = float(totalCols) / cols; // 16 / 4 = 4 columns per block

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            float sum = 0;
            int count = 0;

            int rowStart = int(r * blockRowF);
            int rowEnd   = int((r + 1) * blockRowF);

            int colStart = colLeft + int(c * blockColF);
            int colEnd   = colLeft + int((c + 1) * blockColF);

            for (int rowIdx = rowStart; rowIdx < rowEnd; rowIdx++) {
                for (int colIdx = colStart; colIdx < colEnd; colIdx++) {
                    sum += frame[rowIdx * NUM_FRAME_COLS + colIdx];
                    count++;
                }
            }

            float avg = sum / count;
            Serial.print(avg, 1);
            Serial.print("\t");
        }
        Serial.println();
    }

    Serial.println("--------------------------------------------------");
}


void HotBox::calculateTemps() {
    float innerSum = 0.0f, midSum = 0.0f, outerSum = 0.0f;
    
    // Counts for each slice
    int innerCount = 0, midCount = 0, outerCount = 0;

    // Loop through each row (24 rows)
    for (int row = 0; row < 24; ++row) {
        // Outer slice (columns 0 to 10)
        for (int col = 0; col <= 10; ++col) {
            outerSum += frame[row * 32 + col];
            ++outerCount;
        }

        // Mid slice (columns 11 to 20)
        for (int col = 11; col <= 20; ++col) {
            midSum += frame[row * 32 + col];
            ++midCount;
        }

        // Inner slice (columns 21 to 32)
        for (int col = 21; col <= 31; ++col) {
            innerSum += frame[row * 32 + col];
            ++innerCount;
        }
    }

    // Check for division by zero (though it shouldn't happen)
    if (innerCount > 0) {
        innerTemp = innerSum / innerCount;
    } else {
        innerTemp = 0.0f;  // Handle edge case
    }

    if (midCount > 0) {
        midTemp = midSum / midCount;
    } else {
        midTemp = 0.0f;  // Handle edge case
    }

    if (outerCount > 0) {
        outerTemp = outerSum / outerCount;
    } else {
        outerTemp = 0.0f;  // Handle edge case
    }

    return;
}


void HotBox::sendCAN() {
    msg.id = 49 + wheel; // Placeholder ID

    Serial.print("----");
    Serial.print(camNum);
    Serial.println("----");
    Serial.print("INNER: ");
    Serial.print(innerTemp);
    Serial.println(" C");
    Serial.print("MID: ");
    Serial.print(midTemp);
    Serial.println(" C");
    Serial.print("OUTER: ");
    Serial.print(midTemp);
    Serial.println(" C");
    Serial.println("--------");

    // multiply temps by 100 to get decimal place in lower byte
    int16_t scaledInnerTemp = static_cast<int16_t>(innerTemp * 100);
    int16_t scaledMidTemp = static_cast<int16_t>(midTemp * 100);
    int16_t scaledOuterTemp = static_cast<int16_t>(outerTemp * 100);

    msg.buf[0] = scaledInnerTemp & 0xFF;        // Lower byte of innerTemp
    msg.buf[1] = (scaledInnerTemp >> 8) & 0xFF; // Upper byte of innerTemp

    msg.buf[2] = scaledMidTemp & 0xFF;          // Lower byte of midTemp
    msg.buf[3] = (scaledMidTemp >> 8) & 0xFF;   // Upper byte of midTemp

    msg.buf[4] = scaledOuterTemp & 0xFF;        // Lower byte of outerTemp
    msg.buf[5] = (scaledOuterTemp >> 8) & 0xFF; // Upper byte of outerTemp

    // Send the CAN message
    can->write(msg);
}

