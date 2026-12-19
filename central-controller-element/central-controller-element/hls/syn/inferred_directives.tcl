# Inferred from syn.compile.pipeline_loops=64
set_directive_pipeline aie_consume_doppler/VITIS_LOOP_270_5
set_directive_pipeline seq_generator/VITIS_LOOP_50_2
# Inferred from performance & pipeline pragmas/directives
set_directive_loop_flatten dummy/VITIS_LOOP_9_1 -off
set_directive_loop_flatten doppler/VITIS_LOOP_118_3
set_directive_array_partition aie_consume_doppler/in_data.imag -dim=1 -type=cyclic -factor=8 in_data.imag
set_directive_array_partition aie_consume_doppler/in_data_mag -dim=1 -type=cyclic -factor=8 in_data_mag
