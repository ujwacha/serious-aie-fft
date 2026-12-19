# 2026-12-02T10:37:49.996679900
import vitis

client = vitis.create_client()
client.set_workspace(path="serious-aie-fft")

proj = client.get_sys_project(name="system_project")

proj.build_container(target = "hw_emu",comp_name = ["adc_source", "fft_accelerator_component"],build_comps = False, container_name = "binary_container_1")

proj.build_container(target = "hw",comp_name = ["adc_source", "fft_accelerator_component"],build_comps = False, container_name = "binary_container_1")

platform = client.create_platform_component(name = "platform",hw_design = "$COMPONENT_LOCATION/../system_project/build/hw/hw_link/binary_container_1.xsa",os = "standalone",cpu = "psv_cortexa72_0",domain_name = "standalone_psv_cortexa72_0",emu_design = "$COMPONENT_LOCATION/../system_project/build/hw_emu/hw_link/binary_container_1.xsa",compiler = "gcc")

platform = client.get_component(name="platform")
domain = platform.get_domain(name="standalone_psv_cortexa72_0")

status = domain.set_lib(lib_name="aiebaremetal", path="$COMPONENT_LOCATION/../../../../amd/2026.1/data/embeddedsw/XilinxProcessorIPLib/drivers/aiebaremetal_v1_0")

status = platform.build()

comp = client.create_app_component(name="app_component",platform = "$COMPONENT_LOCATION/../platform/export/platform/platform.xpfm",domain = "standalone_psv_cortexa72_0")

comp = client.get_component(name="app_component")
status = comp.import_files(from_loc="", files=["/home/utsav/major_project/repos/serious-aie-fft/fft_accelerator_component/build/hw/Work/baremetal_metadata_compile.cpp"], is_skip_copy_sources = False)

comp.set_app_config(key = "USER_COMPILE_DEFINITIONS", values = ["__PS_BARE_METAL__"])

component = client.get_component(name="app_component")

lscript = component.get_ld_script(path="/home/utsav/major_project/repos/serious-aie-fft/app_component/src/lscript.ld")

lscript.set_heap_size("0x10000")

status = platform.build()

comp.build()

vitis.dispose()

