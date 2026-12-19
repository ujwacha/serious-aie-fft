# 2026-12-04T14:33:38.118947987
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

comp = client.get_component(name="central-controller-element")
comp.run(operation="C_SIMULATION")

vitis.dispose()

