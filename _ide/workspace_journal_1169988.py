# 2026-12-03T18:49:41.255627249
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="fft_accelerator_component")
comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="hw")

status = comp.clean(target="hw")

comp.build(target="hw")

comp.build(target="hw")

comp.build(target="hw")

comp.build(target="x86sim")

comp.build(target="x86sim")

comp.build(target="hw")

status = comp.clean(target="hw")

comp.build(target="hw")

comp.build(target="x86sim")

comp.build(target="hw")

vitis.dispose()

