# 2026-12-04T13:45:25.136011426
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="x86sim")

status = comp.clean(target="hw")

comp.build(target="hw")

vitis.dispose()

