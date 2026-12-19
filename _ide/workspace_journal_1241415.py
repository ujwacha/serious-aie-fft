# 2026-12-04T13:35:49.310910290
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="hw")

status = comp.clean(target="hw")

comp.build(target="hw")

status = comp.clean(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

vitis.dispose()

