// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2026.1 (64-bit)
// Tool Version Limit: 2026.06
// Copyright 1986-2022 Xilinx, Inc. All Rights Reserved.
// Copyright 2022-2026 Advanced Micro Devices, Inc. All Rights Reserved.
// 
// ==============================================================
/***************************** Include Files *********************************/
#include "xadc_source.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XAdc_source_CfgInitialize(XAdc_source *InstancePtr, XAdc_source_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XAdc_source_Start(XAdc_source *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL) & 0x80;
    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XAdc_source_IsDone(XAdc_source *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XAdc_source_IsIdle(XAdc_source *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XAdc_source_IsReady(XAdc_source *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XAdc_source_EnableAutoRestart(XAdc_source *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XAdc_source_DisableAutoRestart(XAdc_source *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_AP_CTRL, 0);
}

void XAdc_source_Set_mm(XAdc_source *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_MM_DATA, (u32)(Data));
    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_MM_DATA + 4, (u32)(Data >> 32));
}

u64 XAdc_source_Get_mm(XAdc_source *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_MM_DATA);
    Data += (u64)XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_MM_DATA + 4) << 32;
    return Data;
}

void XAdc_source_Set_num_chirps(XAdc_source *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_NUM_CHIRPS_DATA, Data);
}

u32 XAdc_source_Get_num_chirps(XAdc_source *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_NUM_CHIRPS_DATA);
    return Data;
}

void XAdc_source_InterruptGlobalEnable(XAdc_source *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_GIE, 1);
}

void XAdc_source_InterruptGlobalDisable(XAdc_source *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_GIE, 0);
}

void XAdc_source_InterruptEnable(XAdc_source *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_IER);
    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_IER, Register | Mask);
}

void XAdc_source_InterruptDisable(XAdc_source *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_IER);
    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_IER, Register & (~Mask));
}

void XAdc_source_InterruptClear(XAdc_source *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAdc_source_WriteReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_ISR, Mask);
}

u32 XAdc_source_InterruptGetEnabled(XAdc_source *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_IER);
}

u32 XAdc_source_InterruptGetStatus(XAdc_source *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XAdc_source_ReadReg(InstancePtr->Control_BaseAddress, XADC_SOURCE_CONTROL_ADDR_ISR);
}

