# 2026-11-30T18:50:41.441809364
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

platform = client.create_platform_component(name = "base_pfm_vek280",hw_design = "$COMPONENT_LOCATION/../../../../base_platform_xcve/vek280_platform_wrapper.xsa",os = "aie_runtime",cpu = "ai_engine",domain_name = "aie_runtime_ai_engine")

platform = client.get_component(name="base_pfm_vek280")
status = platform.build()

comp = client.get_component(name="fft_accelerator_component")
status = comp.clean(target="hw")

comp.build(target="hw")

comp.build(target="hw")

