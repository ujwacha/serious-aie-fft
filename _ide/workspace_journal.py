# 2026-12-13T17:50:02.464082117
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

vitis.dispose()

