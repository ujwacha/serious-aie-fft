# 2026-12-07T15:51:33.930379447
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

vitis.dispose()

