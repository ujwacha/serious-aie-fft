# 2026-12-01T16:12:24.180738769
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

client.delete_component(name="aie_component")

client.delete_component(name="aie_component")

client.delete_component(name="componentName")

client.delete_component(name="componentName")

client.delete_component(name="componentName")

proj = client.create_sys_project(name="system_project", platform="$COMPONENT_LOCATION/../base_pfm_vek280/export/base_pfm_vek280/base_pfm_vek280.xpfm", template="empty_accelerated_application", packaging_mode="edf")

proj = client.get_sys_project(name="system_project")

status = proj.add_container(name="binary_container_1")

proj = proj.add_component(name="central-controller-element", container_name="binary_container_1")

proj = proj.add_component(name="fft_accelerator_component", container_name="binary_container_1")

proj.build_container(target = "hw",comp_name = ["fft_accelerator_component"],build_comps = False, container_name = "binary_container_1")

status = proj.clean(target="hw")

status = proj.clean(target="hw")

proj.build_container(target = "hw",comp_name = ["fft_accelerator_component"],build_comps = False, container_name = "binary_container_1")

proj = proj.add_component(name="adc_source", container_name="binary_container_1")

proj.build_container(target = "hw",comp_name = ["adc_source", "fft_accelerator_component"],build_comps = False, container_name = "binary_container_1")

proj.build_container(target = "hw",comp_name = ["adc_source", "fft_accelerator_component"],build_comps = False, container_name = "binary_container_1")

vitis.dispose()

