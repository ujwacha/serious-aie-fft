# 2026-12-04T13:28:13.660581623
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

vitis.dispose()

