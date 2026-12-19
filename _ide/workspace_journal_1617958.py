# 2026-11-30T18:26:43.279920683
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

cfg = client.get_config_file(path="/home/utsav/major_project/repos/serious-aie-fft/central-controller-element/hls_config.cfg")

cfg.set_value(section="hls", key="package.output.format", value="xo")

vitis.dispose()

