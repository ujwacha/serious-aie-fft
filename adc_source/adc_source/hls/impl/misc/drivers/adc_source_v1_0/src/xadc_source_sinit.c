// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2026.1 (64-bit)
// Tool Version Limit: 2026.06
// Copyright 1986-2022 Xilinx, Inc. All Rights Reserved.
// Copyright 2022-2026 Advanced Micro Devices, Inc. All Rights Reserved.
// 
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#ifdef SDT
#include "xparameters.h"
#endif
#include "xadc_source.h"

extern XAdc_source_Config XAdc_source_ConfigTable[];

#ifdef SDT
XAdc_source_Config *XAdc_source_LookupConfig(UINTPTR BaseAddress) {
	XAdc_source_Config *ConfigPtr = NULL;

	int Index;

	for (Index = (u32)0x0; XAdc_source_ConfigTable[Index].Name != NULL; Index++) {
		if (!BaseAddress || XAdc_source_ConfigTable[Index].Control_BaseAddress == BaseAddress) {
			ConfigPtr = &XAdc_source_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XAdc_source_Initialize(XAdc_source *InstancePtr, UINTPTR BaseAddress) {
	XAdc_source_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XAdc_source_LookupConfig(BaseAddress);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XAdc_source_CfgInitialize(InstancePtr, ConfigPtr);
}
#else
XAdc_source_Config *XAdc_source_LookupConfig(u16 DeviceId) {
	XAdc_source_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XADC_SOURCE_NUM_INSTANCES; Index++) {
		if (XAdc_source_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XAdc_source_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XAdc_source_Initialize(XAdc_source *InstancePtr, u16 DeviceId) {
	XAdc_source_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XAdc_source_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XAdc_source_CfgInitialize(InstancePtr, ConfigPtr);
}
#endif

#endif

