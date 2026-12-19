// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2026.1 (64-bit)
// Tool Version Limit: 2026.06
// Copyright 1986-2022 Xilinx, Inc. All Rights Reserved.
// Copyright 2022-2026 Advanced Micro Devices, Inc. All Rights Reserved.
// 
// ==============================================================
#ifndef XADC_SOURCE_H
#define XADC_SOURCE_H

#ifdef __cplusplus
extern "C" {
#endif

/***************************** Include Files *********************************/
#ifndef __linux__
#include "xil_types.h"
#include "xil_assert.h"
#include "xstatus.h"
#include "xil_io.h"
#else
#include <stdint.h>
#include <assert.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stddef.h>
#endif
#include "xadc_source_hw.h"

/**************************** Type Definitions ******************************/
#ifdef __linux__
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#else
typedef struct {
#ifdef SDT
    char *Name;
#else
    u16 DeviceId;
#endif
    u64 Control_BaseAddress;
} XAdc_source_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XAdc_source;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XAdc_source_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XAdc_source_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XAdc_source_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XAdc_source_ReadReg(BaseAddress, RegOffset) \
    *(volatile u32*)((BaseAddress) + (RegOffset))

#define Xil_AssertVoid(expr)    assert(expr)
#define Xil_AssertNonvoid(expr) assert(expr)

#define XST_SUCCESS             0
#define XST_DEVICE_NOT_FOUND    2
#define XST_OPEN_DEVICE_FAILED  3
#define XIL_COMPONENT_IS_READY  1
#endif

/************************** Function Prototypes *****************************/
#ifndef __linux__
#ifdef SDT
int XAdc_source_Initialize(XAdc_source *InstancePtr, UINTPTR BaseAddress);
XAdc_source_Config* XAdc_source_LookupConfig(UINTPTR BaseAddress);
#else
int XAdc_source_Initialize(XAdc_source *InstancePtr, u16 DeviceId);
XAdc_source_Config* XAdc_source_LookupConfig(u16 DeviceId);
#endif
int XAdc_source_CfgInitialize(XAdc_source *InstancePtr, XAdc_source_Config *ConfigPtr);
#else
int XAdc_source_Initialize(XAdc_source *InstancePtr, const char* InstanceName);
int XAdc_source_Release(XAdc_source *InstancePtr);
#endif

void XAdc_source_Start(XAdc_source *InstancePtr);
u32 XAdc_source_IsDone(XAdc_source *InstancePtr);
u32 XAdc_source_IsIdle(XAdc_source *InstancePtr);
u32 XAdc_source_IsReady(XAdc_source *InstancePtr);
void XAdc_source_EnableAutoRestart(XAdc_source *InstancePtr);
void XAdc_source_DisableAutoRestart(XAdc_source *InstancePtr);

void XAdc_source_Set_mm(XAdc_source *InstancePtr, u64 Data);
u64 XAdc_source_Get_mm(XAdc_source *InstancePtr);
void XAdc_source_Set_num_chirps(XAdc_source *InstancePtr, u32 Data);
u32 XAdc_source_Get_num_chirps(XAdc_source *InstancePtr);

void XAdc_source_InterruptGlobalEnable(XAdc_source *InstancePtr);
void XAdc_source_InterruptGlobalDisable(XAdc_source *InstancePtr);
void XAdc_source_InterruptEnable(XAdc_source *InstancePtr, u32 Mask);
void XAdc_source_InterruptDisable(XAdc_source *InstancePtr, u32 Mask);
void XAdc_source_InterruptClear(XAdc_source *InstancePtr, u32 Mask);
u32 XAdc_source_InterruptGetEnabled(XAdc_source *InstancePtr);
u32 XAdc_source_InterruptGetStatus(XAdc_source *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
