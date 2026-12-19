# 2026-11-30T22:01:47.303713155
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="aie_component")
status = comp.clean(target="hw")

comp.build(target="hw")

comp = client.get_component(name="fft_accelerator_component")
status = comp.clean(target="hw")

comp.build(target="hw")

