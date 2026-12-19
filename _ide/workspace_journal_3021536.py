# 2026-12-08T12:08:23.074593542
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

proj = client.get_sys_project(name="system_project")

proj.build(target = "hw_emu",comp_name = ["fft_accelerator_component"],build_comps = False)

vitis.dispose()

