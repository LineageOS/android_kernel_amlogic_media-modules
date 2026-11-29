#ifndef R836_API_H
#define R836_API_H

#include "AVL_Tuner.h"
#include "R836.h"

#ifdef AVL_CPLUSPLUS
extern "C" {
#endif

	AVL_uint32  R836_Initialize(struct AVL_Tuner * pTuner );
	AVL_uint32  R836_Lock(struct AVL_Tuner * pTuner );
	AVL_uint32  R836_GetLockStatus(struct AVL_Tuner * pTuner);
	AVL_uint32  R836_GetRFStrength(AVL_Tuner *pTuner, AVL_int32 *power);
	AVL_uint32  R836_SetPowerMode(AVL_Tuner *pTuner, AVL_int32 mode);
	AVL_uint32  R836_SetLoopthrough(AVL_Tuner *pTuner, AVL_int32 bEnable);
#ifdef AVL_CPLUSPLUS
}
#endif

#endif