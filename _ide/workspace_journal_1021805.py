# 2026-11-18T17:03:43.760082107
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="hw")

vitis.dispose()

