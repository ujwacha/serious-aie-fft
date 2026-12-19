
wire kernel_monitor_reset;
wire kernel_monitor_clock;
wire kernel_monitor_report;
assign kernel_monitor_reset = ~ap_rst_n;
assign kernel_monitor_clock = ap_clk;
assign kernel_monitor_report = 1'b0;
wire [5:0] axis_block_sigs;
wire [13:0] inst_idle_sigs;
wire [2:0] inst_block_sigs;
wire kernel_block;

assign axis_block_sigs[0] = ~adc_forward_U0.grp_adc_forward_Pipeline_VITIS_LOOP_57_3_fu_60.in_adc0_TDATA_blk_n;
assign axis_block_sigs[1] = ~adc_forward_U0.grp_adc_forward_Pipeline_VITIS_LOOP_57_3_fu_60.out_r_00_TDATA_blk_n;
assign axis_block_sigs[2] = ~Block_entry_gmem_wr_proc_U0.grp_aie_range_consume_fu_118.grp_aie_range_consume_Pipeline_VITIS_LOOP_102_3_fu_859.in_r_00_TDATA_blk_n;
assign axis_block_sigs[3] = ~Block_entry_gmem_wr_proc_U0.grp_aie_range_consume_fu_118.grp_aie_range_consume_Pipeline_VITIS_LOOP_120_5_fu_879.in_r_00_TDATA_blk_n;
assign axis_block_sigs[4] = ~Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.grp_doppler_forward_one_fu_152.out_d_01_TDATA_blk_n;
assign axis_block_sigs[5] = ~Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.grp_aie_consume_doppler_fu_168.grp_aie_consume_doppler_Pipeline_VITIS_LOOP_206_1_fu_319.in_d_01_TDATA_blk_n;

assign inst_idle_sigs[0] = adc_forward_U0.ap_idle;
assign inst_block_sigs[0] = (adc_forward_U0.ap_done & ~adc_forward_U0.ap_continue);
assign inst_idle_sigs[1] = Block_entry_gmem_wr_proc_U0.ap_idle;
assign inst_block_sigs[1] = (Block_entry_gmem_wr_proc_U0.ap_done & ~Block_entry_gmem_wr_proc_U0.ap_continue) | ~Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.grp_aie_consume_doppler_fu_168.grp_aie_consume_doppler_Pipeline_VITIS_LOOP_349_10_fu_466.doppler_mask_stream_blk_n | ~Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.doppler_mask_stream_blk_n;
assign inst_idle_sigs[2] = dummy_U0.ap_idle;
assign inst_block_sigs[2] = (dummy_U0.ap_done & ~dummy_U0.ap_continue) | ~dummy_U0.doppler_mask_stream_blk_n | ~dummy_U0.grp_dummy_Pipeline_VITIS_LOOP_15_2_fu_28.doppler_mask_stream_blk_n;

assign inst_idle_sigs[3] = 1'b0;
assign inst_idle_sigs[4] = adc_forward_U0.ap_idle;
assign inst_idle_sigs[5] = adc_forward_U0.grp_adc_forward_Pipeline_VITIS_LOOP_57_3_fu_60.ap_idle;
assign inst_idle_sigs[6] = Block_entry_gmem_wr_proc_U0.ap_idle;
assign inst_idle_sigs[7] = Block_entry_gmem_wr_proc_U0.grp_aie_range_consume_fu_118.ap_idle;
assign inst_idle_sigs[8] = Block_entry_gmem_wr_proc_U0.grp_aie_range_consume_fu_118.grp_aie_range_consume_Pipeline_VITIS_LOOP_102_3_fu_859.ap_idle;
assign inst_idle_sigs[9] = Block_entry_gmem_wr_proc_U0.grp_aie_range_consume_fu_118.grp_aie_range_consume_Pipeline_VITIS_LOOP_120_5_fu_879.ap_idle;
assign inst_idle_sigs[10] = Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.ap_idle;
assign inst_idle_sigs[11] = Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.grp_doppler_forward_one_fu_152.ap_idle;
assign inst_idle_sigs[12] = Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.grp_aie_consume_doppler_fu_168.ap_idle;
assign inst_idle_sigs[13] = Block_entry_gmem_wr_proc_U0.grp_doppler_fu_148.grp_aie_consume_doppler_fu_168.grp_aie_consume_doppler_Pipeline_VITIS_LOOP_206_1_fu_319.ap_idle;

kernel_hls_deadlock_idx0_monitor kernel_hls_deadlock_idx0_monitor_U (
    .clock(kernel_monitor_clock),
    .reset(kernel_monitor_reset),
    .axis_block_sigs(axis_block_sigs),
    .inst_idle_sigs(inst_idle_sigs),
    .inst_block_sigs(inst_block_sigs),
    .block(kernel_block)
);


always @ (kernel_block or kernel_monitor_reset) begin
    if (kernel_block == 1'b1 && kernel_monitor_reset == 1'b0) begin
        find_kernel_block = 1'b1;
    end
    else begin
        find_kernel_block = 1'b0;
    end
end
