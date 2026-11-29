/*------------------------------------------------------------------------------
  Copyright 2016 Sony Semiconductor Solutions Corporation

  Last Updated    : 2016/08/01
  Modification ID : b30d76210d343216ea52b88e9b450c8fd5c0359f
------------------------------------------------------------------------------*/
#include <linux/mutex.h>
#include "sony_tuner_r836.h"

/*------------------------------------------------------------------------------
 Driver Version
------------------------------------------------------------------------------*/
const char* sony_tuner_r836_version =  "1.0.0.0";
sony_r836_t *g_pR836Tuner=NULL;

static DEFINE_MUTEX(gR836_mutex);

/*------------------------------------------------------------------------------
 Static Function Prototypes
------------------------------------------------------------------------------*/
static sony_result_t sony_tuner_r836_Initialize(sony_tuner_terr_cable_t * pTuner);

static sony_result_t sony_tuner_r836_Tune(sony_tuner_terr_cable_t * pTuner,
                                             uint32_t frequency,
                                             sony_dtv_system_t system,
                                             sony_dtv_bandwidth_t bandwidth);

static sony_result_t sony_tuner_r836_Sleep(sony_tuner_terr_cable_t * pTuner);

static sony_result_t sony_tuner_r836_Shutdown(sony_tuner_terr_cable_t * pTuner);

static sony_result_t sony_tuner_r836_ReadRFLevel(sony_tuner_terr_cable_t * pTuner, int32_t * pRFLevel);

/*------------------------------------------------------------------------------
 Functions
------------------------------------------------------------------------------*/
sony_result_t sony_tuner_r836_Create(sony_tuner_terr_cable_t * pTuner,
                                      uint8_t i2cAddress,
                                      sony_i2c_t * pI2c,
                                      uint32_t configFlags,
                                      int dev_id,
                                      sony_r836_t * pR836Tuner)
{
    sony_result_t result = SONY_RESULT_OK;
    SONY_TRACE_ENTER ("sony_tuner_r836_Create");

    if ((!pI2c) || (!pR836Tuner) || (!pTuner)) {
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }
    pR836Tuner->state = SONY_R836_STATE_UNKNOWN; /* Chip is not accessed for now. */
    pR836Tuner->pI2c = pI2c;
    pR836Tuner->i2cAddress = i2cAddress;
    pR836Tuner->flags = configFlags;
    pR836Tuner->frequencykHz = 0;
    pR836Tuner->tvSystem = R836_STD_SIZE;
    pR836Tuner->dev_id = dev_id;
    pR836Tuner->user = NULL;

    /* Create local copy of instance data. */
    pTuner->Initialize = sony_tuner_r836_Initialize;
    pTuner->Tune = sony_tuner_r836_Tune;
    pTuner->Sleep = sony_tuner_r836_Sleep;
    pTuner->Shutdown = sony_tuner_r836_Shutdown;
    pTuner->ReadRFLevel = sony_tuner_r836_ReadRFLevel;
    pTuner->CalcRFLevelFromAGC = NULL;
    pTuner->system = SONY_DTV_SYSTEM_UNKNOWN;
    pTuner->bandwidth = SONY_DTV_BW_UNKNOWN;
    pTuner->frequencyKHz = 0;
    pTuner->i2cAddress = i2cAddress;
    pTuner->pI2c = pI2c;
    pTuner->flags = configFlags;
    pTuner->user = pR836Tuner;

    SONY_TRACE_RETURN (result);
}

/*------------------------------------------------------------------------------
 Static Functions
------------------------------------------------------------------------------*/
static sony_result_t sony_tuner_r836_Initialize (sony_tuner_terr_cable_t * pTuner)
{
    sony_result_t result = SONY_RESULT_OK;
    R836_ErrCode rc;

    SONY_TRACE_ENTER ("sony_tuner_r836_Initialize");

    if (!pTuner || !pTuner->user) {
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }

    mutex_lock(&gR836_mutex);
    g_pR836Tuner=(sony_r836_t *)pTuner->user;
    /* Call into underlying driver. */
    rc = R836_Init();
    if (rc!=R836_RT_Success) {
        result=SONY_RESULT_ERROR_OTHER;
    }
    g_pR836Tuner->state = SONY_R836_STATE_SLEEP;
    g_pR836Tuner->tvSystem = R836_STD_SIZE;
    g_pR836Tuner->frequencykHz=0;
    mutex_unlock(&gR836_mutex);

    /* Device is in "Power Save" state. */
    pTuner->system = SONY_DTV_SYSTEM_UNKNOWN;
    pTuner->frequencyKHz = 0;
    pTuner->bandwidth = SONY_DTV_BW_UNKNOWN;

    SONY_TRACE_RETURN (result);
}

static sony_result_t sony_tuner_r836_Tune (sony_tuner_terr_cable_t * pTuner,
                                           uint32_t frequency,
                                           sony_dtv_system_t system,
                                           sony_dtv_bandwidth_t bandwidth)
{
    sony_result_t result = SONY_RESULT_OK;
    R836_Standard_Type aSystem;
    R836_Set_Info R836_INFO;
    R836_ErrCode rc;

    SONY_TRACE_ENTER ("sony_tuner_r836_Tune");

    if (!pTuner || !pTuner->user) {
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }

    /* Convert system, bandwidth into dtv system. */
    switch (system) {
    case SONY_DTV_SYSTEM_DVBC:
        switch (bandwidth) {
        case SONY_DTV_BW_6_MHZ:
            aSystem = R836_DVB_C_6M_IF_5M;
            break;
        case SONY_DTV_BW_7_MHZ:
            /* 7MHZ BW setting is the same as 8MHz BW */
        case SONY_DTV_BW_8_MHZ:
            aSystem = R836_DVB_C_8M_IF_5M;
            break;
        default:
            SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
        }
        break;

    case SONY_DTV_SYSTEM_DVBT:
        switch (bandwidth) {
        case SONY_DTV_BW_6_MHZ:
            aSystem = R836_DVB_T2_6M_IF_5M;
            break;
        case SONY_DTV_BW_7_MHZ:
            aSystem = R836_DVB_T2_7M_IF_5M;
            break;
        case SONY_DTV_BW_8_MHZ:
            aSystem = R836_DVB_T_8M_IF_5M;
            break;
        default:
            SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
        }
        break;

    case SONY_DTV_SYSTEM_DVBT2:
        switch (bandwidth) {
        case SONY_DTV_BW_1_7_MHZ:
            aSystem = R836_DVB_T2_1_7M_IF_5M;
            break;
        case SONY_DTV_BW_6_MHZ:
            aSystem = R836_DVB_T2_6M_IF_5M;
            break;
        case SONY_DTV_BW_7_MHZ:
            aSystem = R836_DVB_T2_7M_IF_5M;
            break;
        case SONY_DTV_BW_8_MHZ:
            aSystem = R836_DVB_T_8M_IF_5M;
            break;
        default:
            SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);

        }
        break;

    case SONY_DTV_SYSTEM_DVBC2:
        switch (bandwidth) {
        case SONY_DTV_BW_6_MHZ:
            aSystem = R836_DVB_C_6M_IF_5M;
            break;
        case SONY_DTV_BW_8_MHZ:
            aSystem = R836_DVB_C_8M_IF_5M;
            break;
        default:
            SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
        }
        break;

    case SONY_DTV_SYSTEM_ISDBT:
        switch (bandwidth) {
        case SONY_DTV_BW_6_MHZ:
            aSystem = R836_ISDB_T_IF_5M;
            break;
        case SONY_DTV_BW_7_MHZ:
            aSystem = R836_DVB_T_8M_IF_5M;
            break;
        case SONY_DTV_BW_8_MHZ:
            aSystem = R836_DVB_T_8M_IF_5M;
            break;
        default:
            SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
        }
        break;

    case SONY_DTV_SYSTEM_ISDBC:
        aSystem = R836_DVB_C_6M_IF_5M; /* ISDB-C uses DVB-C 6MHz BW setting */
        break;

    case SONY_DTV_SYSTEM_J83B:
        switch (bandwidth) {
        case SONY_DTV_BW_J83B_5_06_5_36_MSPS:
            aSystem = R836_J83B_IF_5M; /* J.83B (5.057, 5.361Msps commonly used in US) uses DVB-C 6MHz BW setting */
            break;
        case SONY_DTV_BW_J83B_5_60_MSPS:
            aSystem = R836_J83B_IF_5M; /* J.83B (5.6Msps used in Japan) uses special setting */
            break;
        default:
            SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
        }
        break;

    /* Intentional fall-through */
    case SONY_DTV_SYSTEM_UNKNOWN:
    default:
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }

    /* Call into underlying driver. */
    R836_INFO.R836_ClkOutMode = R836_CLK_OUT_OFF;
    R836_INFO.R836_IfAgc_Select = R836_IF_AGC1;
    R836_INFO.R836_LT = R836_LT_OFF;

    mutex_lock(&gR836_mutex);
    g_pR836Tuner=(sony_r836_t *)pTuner->user;
    R836_INFO.RF_KHz = g_pR836Tuner->frequencykHz = frequency;
    R836_INFO.R836_Standard = g_pR836Tuner->tvSystem = aSystem;

    rc = R836_SetPllData(R836_INFO);
    if (rc != R836_RT_Success) {
        mutex_unlock(&gR836_mutex);
        pTuner->system = SONY_DTV_SYSTEM_UNKNOWN;
        pTuner->frequencyKHz = 0;
        pTuner->bandwidth = SONY_DTV_BW_UNKNOWN;
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_OTHER);
    }
    g_pR836Tuner->state = SONY_R836_STATE_ACTIVE;
    mutex_unlock(&gR836_mutex);

    /* Allow the tuner time to settle */
    SONY_SLEEP(50);

    /* Assign current values. */
    pTuner->system = system;
    pTuner->frequencyKHz = frequency;
    pTuner->bandwidth = bandwidth;

    SONY_TRACE_RETURN (result);
}

static sony_result_t sony_tuner_r836_Sleep (sony_tuner_terr_cable_t * pTuner)
{
    sony_result_t result = SONY_RESULT_OK;
    R836_ErrCode rc;

    SONY_TRACE_ENTER ("sony_tuner_r836_Sleep");

    if (!pTuner || !pTuner->user) {
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }

    /* Call into underlying driver. */
    mutex_lock(&gR836_mutex);
    g_pR836Tuner=(sony_r836_t *)pTuner->user;
    rc=R836_Standby(R836_LT_ON);
    if (rc != R836_RT_Success) {
        result=SONY_RESULT_ERROR_OTHER;
    }
    g_pR836Tuner->frequencykHz=0;
    g_pR836Tuner->state = SONY_R836_STATE_SLEEP;
    g_pR836Tuner->tvSystem = R836_STD_SIZE;
    mutex_unlock(&gR836_mutex);

    /* Device is in "Power Save" state. */
    pTuner->system = SONY_DTV_SYSTEM_UNKNOWN;
    pTuner->frequencyKHz = 0;
    pTuner->bandwidth = SONY_DTV_BW_UNKNOWN;

    SONY_TRACE_RETURN (result);
}

static sony_result_t sony_tuner_r836_Shutdown (sony_tuner_terr_cable_t * pTuner)
{
    sony_result_t result = SONY_RESULT_OK;
    R836_ErrCode rc;

    SONY_TRACE_ENTER ("sony_tuner_r836_Shutdown");

    if (!pTuner || !pTuner->user) {
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }

    /* Call into underlying driver. */
    mutex_lock(&gR836_mutex);
    g_pR836Tuner=(sony_r836_t *)pTuner->user;
    rc=R836_Standby(R836_LT_ON);
    if (rc != R836_RT_Success) {
        result=SONY_RESULT_ERROR_OTHER;
    }
    g_pR836Tuner->frequencykHz=0;
    g_pR836Tuner->state = SONY_R836_STATE_SLEEP;
    g_pR836Tuner->tvSystem = R836_STD_SIZE;
    mutex_unlock(&gR836_mutex);

    /* Device is in "Power Save" state. */
    pTuner->system = SONY_DTV_SYSTEM_UNKNOWN;
    pTuner->frequencyKHz = 0;
    pTuner->bandwidth = SONY_DTV_BW_UNKNOWN;

    SONY_TRACE_RETURN (result);
}

static sony_result_t sony_tuner_r836_ReadRFLevel (sony_tuner_terr_cable_t * pTuner, int32_t * pRFLevel)
{
    sony_result_t result = SONY_RESULT_OK;
    R836_ErrCode rc;
    SONY_TRACE_ENTER ("sony_tuner_r836_ReadRFLevel");

    if (!pTuner || !pTuner->user || !pRFLevel) {
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_ARG);
    }

    mutex_lock(&gR836_mutex);
    g_pR836Tuner=(sony_r836_t *)pTuner->user;
    rc = R836_GetTotalRssiX1000(g_pR836Tuner->frequencykHz, g_pR836Tuner->tvSystem, pRFLevel);
    mutex_unlock(&gR836_mutex);
    if(rc!=R836_RT_Success){
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_OTHER);
    }

    /* Add IFOUT value */
    switch (pTuner->system) {
    case SONY_DTV_SYSTEM_DVBT:
    case SONY_DTV_SYSTEM_DVBT2:
    case SONY_DTV_SYSTEM_DVBC2:
        *pRFLevel -= 4000; /* -4.0dBm */
        break;

    case SONY_DTV_SYSTEM_DVBC:
    case SONY_DTV_SYSTEM_ISDBC:
    case SONY_DTV_SYSTEM_J83B:
        *pRFLevel -= 1500; /* -1.5dBm */
        break;

    case SONY_DTV_SYSTEM_ISDBT:
        *pRFLevel -= 4500; /* -4.5dBm */
        break;

    default:
        SONY_TRACE_RETURN (SONY_RESULT_ERROR_NOSUPPORT);
    }

    SONY_TRACE_RETURN (result);
}
