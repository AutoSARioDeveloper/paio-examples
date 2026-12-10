/***********************************************************************************************************************
 *  COPYRIGHT
 *  -------------------------------------------------------------------------------------------------------------------
 *  Copyright (c) 2026 by PopcornSAR Co.,Ltd. All rights reserved.
 *  This software is copyright protected and proprietary to PopcornSAR Co.,Ltd.
 *  PopcornSAR Co.,Ltd. grants to you only those rights as set out in the license conditions.
 *  All other rights remain with PopcornSAR Co.,Ltd.
 *  -------------------------------------------------------------------------------------------------------------------
 *  *******************************************************************************************************************/

/**
 * \file Sensor.h
 * \brief Component-local declarations of 'Sensor' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_Sensor.h — do not re-declare them here.
 */

#if !defined (SENSOR_H)
#define SENSOR_H

/** CalibGain of FrmSensorCalibration carries 0.001 per bit: this value is a gain of 1.0. */
#define SENSOR_GAIN_UNITY               (1000)

/** Step cycles (100 ms each) the SensorAlive counter may keep one value before the
 *  sensor value counts as frozen: six cycles, 600 ms. Longer than the 0.5 s alive
 *  timeout of RpSensorRaw, so a frame that stops is reported as a timeout and only
 *  a frame that keeps arriving with an unchanged counter as frozen. */
#define SENSOR_ALIVE_FROZEN_CYCLES      (6u)

/** Step cycles between two status lines: ten cycles, 1 s. */
#define SENSOR_STATUS_CYCLES            (10u)

#endif /* !defined (SENSOR_H) */

/***********************************************************************************************************************
 *  END OF FILE: Sensor.h
 **********************************************************************************************************************/
