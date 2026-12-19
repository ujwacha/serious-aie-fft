# 2026-12-07T14:27:17.697985322
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

vitis.dispose()

