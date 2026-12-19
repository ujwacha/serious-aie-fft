# 2026-12-02T20:45:29.878391500
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="app_component")
status = comp.clean()

platform = client.get_component(name="platform")
status = platform.build()

comp.build()

proj = client.get_sys_project(name="system_project")

proj.build(target = "hw_emu",build_comps = False)

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

vitis.dispose()

