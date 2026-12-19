# 2026-11-18T21:45:35.396414662
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="central-controller-element")
comp.run(operation="C_SIMULATION")

vitis.dispose()

