# 2026-11-30T22:07:17.850442287
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
status = comp.clean(target="hw")

comp.build(target="hw")

