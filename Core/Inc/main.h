/**
 * @file           : main.h
 * @brief          : Core application header for Deepfake Detection System.
 * @author         : Vadlamudi Jyothsna
 * @project        : STM32 AI Inference Platform
 * * This file handles the essential hardware abstraction and global
 * definitions required for the AI model integration on the STM32F4.
 */

#ifndef __MAIN_CORE_H
#define __MAIN_CORE_H

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Standard Dependencies                                                      */
/* -------------------------------------------------------------------------- */
#include "stm32f4xx_hal.h"

/* -------------------------------------------------------------------------- */
/* Application Prototypes                                                     */
/* -------------------------------------------------------------------------- */

/**
 * @brief  Global error management function.
 * Used to catch initialization failures or inference timeouts.
 */
void Error_Handler(void);

/* -------------------------------------------------------------------------- */
/* Custom User Definitions                                                    */
/* -------------------------------------------------------------------------- */

/* Place any specific peripheral macros or bitmasks below this line */


/* -------------------------------------------------------------------------- */
/* Guard Termination                                                          */
/* -------------------------------------------------------------------------- */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_CORE_H */
