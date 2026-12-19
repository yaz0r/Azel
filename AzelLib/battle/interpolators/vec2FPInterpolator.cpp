#include "PDS.h"
#include "vec2FPInterpolator.h"
#include "kernel/debug/trace.h"

// BTL_A3::0606297a
void vec2FPInterpolator_Init(sVec2FPInterpolator* pThis)
{
    // Arithmetic shift, not a division: negative odd deltas round down
    pThis->m18_middleValue.m0_X = (s32)(pThis->m24_targetValue.m0_X - pThis->mC_startValue.m0_X) >> 1;
    pThis->m18_middleValue.m4_Y = (s32)(pThis->m24_targetValue.m4_Y - pThis->mC_startValue.m4_Y) >> 1;
    pThis->m18_middleValue.m8_Z = (s32)(pThis->m24_targetValue.m8_Z - pThis->mC_startValue.m8_Z) >> 1;
    pThis->m30_currentStepValue = 0;
    pThis->m34_stepIncrement = FP_Div(0x8000000, fixedPoint::fromInteger(pThis->m38_interpolationLength));
    pThis->m0_currentValue = pThis->mC_startValue;
}

// BTL_A3::060629c2
s32 vec2FPInterpolator_Step(sVec2FPInterpolator* pThis)
{
    if (pThis->m30_currentStepValue > 0x7ffffff)
    {
        pThis->m30_currentStepValue = 0x8000000;
        pThis->m34_stepIncrement = 0;
        pThis->m0_currentValue = pThis->m24_targetValue;
        return true;
    }
    else
    {
        pThis->m0_currentValue = (pThis->m18_middleValue + pThis->mC_startValue) - MTH_Mul(getCos(pThis->m30_currentStepValue.getInteger()), pThis->m18_middleValue);
        pThis->m30_currentStepValue += pThis->m34_stepIncrement;

        if (isTraceEnabled())
        {
            addTraceLog(pThis->m0_currentValue, "vec2FPInterpolator_Init m0_currentValue");
        }

        return false;
    }
}
