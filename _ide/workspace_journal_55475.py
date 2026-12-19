# 2026-12-07T15:52:58.610296726
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="x86sim")

vitis.dispose()

