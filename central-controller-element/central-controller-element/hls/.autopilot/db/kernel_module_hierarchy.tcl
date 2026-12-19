set ModuleHierarchy {[{
"Name" : "kernel", "RefName" : "kernel","ID" : "0","Type" : "dataflow",
"SubInsts" : [
	{"Name" : "adc_forward_U0", "RefName" : "adc_forward","ID" : "1","Type" : "sequential",
		"SubLoops" : [
		{"Name" : "VITIS_LOOP_52_1","RefName" : "VITIS_LOOP_52_1","ID" : "2","Type" : "no",
		"SubInsts" : [
		{"Name" : "grp_adc_forward_Pipeline_VITIS_LOOP_57_3_fu_60", "RefName" : "adc_forward_Pipeline_VITIS_LOOP_57_3","ID" : "3","Type" : "sequential",
				"SubLoops" : [
				{"Name" : "VITIS_LOOP_57_3","RefName" : "VITIS_LOOP_57_3","ID" : "4","Type" : "pipeline"},]},]},]},
	{"Name" : "Block_entry_gmem_wr_proc_U0", "RefName" : "Block_entry_gmem_wr_proc","ID" : "5","Type" : "sequential",
		"SubInsts" : [
		{"Name" : "grp_aie_range_consume_fu_118", "RefName" : "aie_range_consume","ID" : "6","Type" : "sequential",
			"SubLoops" : [
			{"Name" : "VITIS_LOOP_92_1","RefName" : "VITIS_LOOP_92_1","ID" : "7","Type" : "no",
			"SubInsts" : [
			{"Name" : "grp_aie_range_consume_Pipeline_VITIS_LOOP_102_3_fu_859", "RefName" : "aie_range_consume_Pipeline_VITIS_LOOP_102_3","ID" : "8","Type" : "sequential",
					"SubLoops" : [
					{"Name" : "VITIS_LOOP_102_3","RefName" : "VITIS_LOOP_102_3","ID" : "9","Type" : "pipeline"},]},
			{"Name" : "grp_aie_range_consume_Pipeline_VITIS_LOOP_10_1_fu_872", "RefName" : "aie_range_consume_Pipeline_VITIS_LOOP_10_1","ID" : "10","Type" : "sequential",
					"SubLoops" : [
					{"Name" : "VITIS_LOOP_10_1","RefName" : "VITIS_LOOP_10_1","ID" : "11","Type" : "pipeline"},]},],
			"SubLoops" : [
			{"Name" : "VITIS_LOOP_113_4","RefName" : "VITIS_LOOP_113_4","ID" : "12","Type" : "no",
				"SubInsts" : [
				{"Name" : "grp_aie_range_consume_Pipeline_VITIS_LOOP_120_5_fu_879", "RefName" : "aie_range_consume_Pipeline_VITIS_LOOP_120_5","ID" : "13","Type" : "sequential",
						"SubLoops" : [
						{"Name" : "VITIS_LOOP_120_5","RefName" : "VITIS_LOOP_120_5","ID" : "14","Type" : "pipeline"},]},
				{"Name" : "grp_aie_range_consume_Pipeline_VITIS_LOOP_130_6_fu_907", "RefName" : "aie_range_consume_Pipeline_VITIS_LOOP_130_6","ID" : "15","Type" : "sequential",
						"SubLoops" : [
						{"Name" : "VITIS_LOOP_130_6","RefName" : "VITIS_LOOP_130_6","ID" : "16","Type" : "pipeline"},]},]},]},]},
		{"Name" : "grp_seq_generator_fu_137", "RefName" : "seq_generator","ID" : "17","Type" : "sequential",
			"SubLoops" : [
			{"Name" : "VITIS_LOOP_29_1","RefName" : "VITIS_LOOP_29_1","ID" : "18","Type" : "no",
			"SubInsts" : [
			{"Name" : "grp_seq_generator_Pipeline_VITIS_LOOP_50_2_fu_111", "RefName" : "seq_generator_Pipeline_VITIS_LOOP_50_2","ID" : "19","Type" : "sequential",
					"SubLoops" : [
					{"Name" : "VITIS_LOOP_50_2","RefName" : "VITIS_LOOP_50_2","ID" : "20","Type" : "pipeline"},]},]},]},
		{"Name" : "grp_doppler_fu_148", "RefName" : "doppler","ID" : "21","Type" : "sequential",
			"SubLoops" : [
			{"Name" : "VITIS_LOOP_106_1","RefName" : "VITIS_LOOP_106_1","ID" : "22","Type" : "no",
			"SubInsts" : [
			{"Name" : "grp_doppler_Pipeline_VITIS_LOOP_112_2_VITIS_LOOP_118_3_fu_143", "RefName" : "doppler_Pipeline_VITIS_LOOP_112_2_VITIS_LOOP_118_3","ID" : "23","Type" : "sequential",
					"SubLoops" : [
					{"Name" : "VITIS_LOOP_112_2_VITIS_LOOP_118_3","RefName" : "VITIS_LOOP_112_2_VITIS_LOOP_118_3","ID" : "24","Type" : "pipeline"},]},],
			"SubLoops" : [
			{"Name" : "VITIS_LOOP_129_4","RefName" : "VITIS_LOOP_129_4","ID" : "25","Type" : "no",
				"SubInsts" : [
				{"Name" : "grp_doppler_forward_one_fu_152", "RefName" : "doppler_forward_one","ID" : "26","Type" : "sequential",
						"SubLoops" : [
						{"Name" : "VITIS_LOOP_146_1","RefName" : "VITIS_LOOP_146_1","ID" : "27","Type" : "pipeline"},]},
				{"Name" : "grp_aie_consume_doppler_fu_168", "RefName" : "aie_consume_doppler","ID" : "28","Type" : "sequential",
						"SubInsts" : [
						{"Name" : "grp_aie_consume_doppler_Pipeline_1_fu_313", "RefName" : "aie_consume_doppler_Pipeline_1","ID" : "29","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "Loop 1","RefName" : "Loop 1","ID" : "30","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_206_1_fu_319", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_206_1","ID" : "31","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_206_1","RefName" : "VITIS_LOOP_206_1","ID" : "32","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_213_2_fu_363", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_213_2","ID" : "33","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_213_2","RefName" : "VITIS_LOOP_213_2","ID" : "34","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_249_3_fu_392", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_249_3","ID" : "35","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_249_3","RefName" : "VITIS_LOOP_249_3","ID" : "36","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_259_4_fu_398", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_259_4","ID" : "37","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_259_4","RefName" : "VITIS_LOOP_259_4","ID" : "38","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_270_5_fu_412", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_270_5","ID" : "39","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_270_5","RefName" : "VITIS_LOOP_270_5","ID" : "40","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_310_6_fu_418", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_310_6","ID" : "41","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_310_6","RefName" : "VITIS_LOOP_310_6","ID" : "42","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_341_9_fu_453", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_341_9","ID" : "43","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_341_9","RefName" : "VITIS_LOOP_341_9","ID" : "44","Type" : "pipeline"},]},
						{"Name" : "grp_aie_consume_doppler_Pipeline_VITIS_LOOP_349_10_fu_466", "RefName" : "aie_consume_doppler_Pipeline_VITIS_LOOP_349_10","ID" : "45","Type" : "sequential",
							"SubLoops" : [
							{"Name" : "VITIS_LOOP_349_10","RefName" : "VITIS_LOOP_349_10","ID" : "46","Type" : "pipeline"},]},]},]},]},]},]},
	{"Name" : "dummy_U0", "RefName" : "dummy","ID" : "47","Type" : "sequential",
		"SubLoops" : [
		{"Name" : "VITIS_LOOP_9_1","RefName" : "VITIS_LOOP_9_1","ID" : "48","Type" : "no",
		"SubInsts" : [
		{"Name" : "grp_dummy_Pipeline_VITIS_LOOP_15_2_fu_28", "RefName" : "dummy_Pipeline_VITIS_LOOP_15_2","ID" : "49","Type" : "sequential",
				"SubLoops" : [
				{"Name" : "VITIS_LOOP_15_2","RefName" : "VITIS_LOOP_15_2","ID" : "50","Type" : "pipeline"},]},]},]},]
}]}