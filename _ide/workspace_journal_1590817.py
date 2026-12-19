# 2026-11-20T15:09:25.615947351
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="hw")

status = comp.clean(target="hw")

comp.build(target="hw")

cfg = client.get_config_file(path="/home/utsav/major_project/repos/serious-aie-fft/fft_accelerator_component/aiecompiler.cfg")

cfg.set_values(key="include", values=["../..", "../../src", "/home/light/FPGA/2026.1/tps/xf_dsp/L1/src/aie", "/home/light/FPGA/2026.1/tps/xf_dsp/L2/include/aie"])

cfg.set_values(key="include", values=["../..", "../../src", "/home/light/FPGA/2026.1/tps/xf_dsp/L2/include/aie"])

cfg.set_values(key="include", values=["../..", "../../src"])

cfg.set_values(key="include", values=["../..", "../../src", "/home/utsav/amd/Vitis_Libraries/dsp/L1/include/aie"])

cfg.set_values(key="include", values=["../..", "../../src", "/home/utsav/amd/Vitis_Libraries/dsp/L1/include/aie", "/home/utsav/amd/Vitis_Libraries/dsp/L2/include/aie"])

cfg.set_values(key="include", values=["../..", "../../src", "/home/utsav/amd/Vitis_Libraries/dsp/L1/include/aie", "/home/utsav/amd/Vitis_Libraries/dsp/L2/include/aie", "/home/utsav/amd/Vitis_Libraries/dsp/L1/src/aie"])

status = comp.clean(target="hw")

comp.build(target="hw")

status = comp.clean(target="hw")

comp.build(target="hw")

status = comp.clean(target="hw")

comp.build(target="hw")

status = comp.update_part(part="")

status = comp.update_part(part="xcve2802-vsvh1760-2MP-e-S")

status = comp.clean(target="hw")

comp.build(target="x86sim")

comp.build(target="hw")

status = comp.clean(target="x86sim")

status = comp.clean(target="hw")

comp.build(target="hw")

vitis.dispose()

