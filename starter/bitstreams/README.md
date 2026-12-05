# TRS-80 FPGA image

`trs80-volume.bin` is the tested AG10KL144H image with protocol-v3 FPGA audio
volume, VGA, PS/2, debugger and cassette support. `trs80.bin` is the same image
for standalone build compatibility. Both are built from the included RTL and
FPGA project. No TRS-80 system ROM is inside these bitstreams; ESP32 firmware
loads the user ROM or original setup monitor into FPGA memory over SPI.

Regenerate: `../scripts/generate_bitstream.sh --name trs80-volume` from a shell
with Quartus and AGM Supra on PATH. See the root build guide.
