# 2026-12-02T09:35:22.374153760
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
status = comp.clean(target="x86sim")

status = comp.clean(target="hw")

comp.build(target="x86sim")

comp.build(target="x86sim")

status = comp.clean(target="x86sim")

comp.build(target="hw")

vitis.dispose()

