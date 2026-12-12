typedef struct MpegMotionState MpegMotionState;

extern unsigned int func_00890E98(MpegMotionState *, int);
extern void func_0088FF18(MpegMotionState *, int predictor[2], int differential[2],
                         int horizontalRange, int verticalRange, int dualPrime,
                         int scaleVertical, int fullPel);

void _motionVectors(MpegMotionState *state, int predictors[2][2][2], int differential[2],
                    int fieldSelect[2][2], int direction, int vectorCount,
                    int vectorFormat, int horizontalRange, int verticalRange,
                    int dualPrime, int scaleVertical)
{
    enum { FieldVectors = 0 };

    if (vectorCount == 1)
    {
        if (vectorFormat == FieldVectors && !dualPrime)
            fieldSelect[1][direction] = fieldSelect[0][direction] = func_00890E98(state, 1);
        func_0088FF18(state, predictors[0][direction], differential, horizontalRange,
                      verticalRange, dualPrime, scaleVertical, 0);
        predictors[1][direction][0] = predictors[0][direction][0];
        predictors[1][direction][1] = predictors[0][direction][1];
    }
    else
    {
        fieldSelect[0][direction] = func_00890E98(state, 1);
        func_0088FF18(state, predictors[0][direction], differential, horizontalRange,
                      verticalRange, dualPrime, scaleVertical, 0);
        fieldSelect[1][direction] = func_00890E98(state, 1);
        func_0088FF18(state, predictors[1][direction], differential, horizontalRange,
                      verticalRange, dualPrime, scaleVertical, 0);
    }
}
