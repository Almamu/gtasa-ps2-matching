const int DCTWidth = 8;

// Scaled Arai, Agui and Nakajima transform, first across rows and then columns.
extern "C" void jpeg_fdct_float(float *block)
{
    float sum0, diff0, sum1, diff1, sum2, diff2, sum3, diff3;
    float stage0, stage1, stage2, evenDiff, evenRotation;
    float rotation, oddLow, oddHigh, diagonal, low, high;
    float *line;
    int index;

    line = block;
    for (index = DCTWidth - 1; index >= 0; --index)
    {
        sum0 = line[0] + line[7];
        diff0 = line[0] - line[7];
        sum1 = line[1] + line[6];
        diff1 = line[1] - line[6];
        sum2 = line[2] + line[5];
        diff2 = line[2] - line[5];
        sum3 = line[3] + line[4];
        diff3 = line[3] - line[4];

        stage0 = sum0 + sum3;
        evenDiff = sum0 - sum3;
        stage1 = sum1 + sum2;
        stage2 = sum1 - sum2;
        line[0] = stage0 + stage1;
        line[4] = stage0 - stage1;

        evenRotation = (stage2 + evenDiff) * 0.707106781f;
        line[2] = evenDiff + evenRotation;
        line[6] = evenDiff - evenRotation;

        stage0 = diff3 + diff2;
        stage1 = diff2 + diff1;
        stage2 = diff1 + diff0;
        rotation = (stage0 - stage2) * 0.382683433f;
        oddLow = 0.541196100f * stage0 + rotation;
        oddHigh = 1.306562965f * stage2 + rotation;
        diagonal = stage1 * 0.707106781f;

        high = diff0 + diagonal;
        low = diff0 - diagonal;
        line[5] = low + oddLow;
        line[3] = low - oddLow;
        line[1] = high + oddHigh;
        line[7] = high - oddHigh;
        line += DCTWidth;
    }

    line = block;
    for (index = DCTWidth - 1; index >= 0; --index)
    {
        sum0 = line[0] + line[56];
        diff0 = line[0] - line[56];
        sum1 = line[8] + line[48];
        diff1 = line[8] - line[48];
        sum2 = line[16] + line[40];
        diff2 = line[16] - line[40];
        sum3 = line[24] + line[32];
        diff3 = line[24] - line[32];

        stage0 = sum0 + sum3;
        evenDiff = sum0 - sum3;
        stage1 = sum1 + sum2;
        stage2 = sum1 - sum2;
        line[0] = stage0 + stage1;
        line[32] = stage0 - stage1;

        evenRotation = (stage2 + evenDiff) * 0.707106781f;
        line[16] = evenDiff + evenRotation;
        line[48] = evenDiff - evenRotation;

        stage0 = diff3 + diff2;
        stage1 = diff2 + diff1;
        stage2 = diff1 + diff0;
        rotation = (stage0 - stage2) * 0.382683433f;
        oddLow = 0.541196100f * stage0 + rotation;
        oddHigh = 1.306562965f * stage2 + rotation;
        diagonal = stage1 * 0.707106781f;

        high = diff0 + diagonal;
        low = diff0 - diagonal;
        line[40] = low + oddLow;
        line[24] = low - oddLow;
        line[8] = high + oddHigh;
        line[56] = high - oddHigh;
        ++line;
    }
}
