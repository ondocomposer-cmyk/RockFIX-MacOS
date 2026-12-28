import os

def file_to_c_array(filepath, var_name):
    with open(filepath, "rb") as f:
        data = f.read()
    size = len(data)
    out = [f"static const size_t {var_name}_size = {size};",
           f"static const unsigned char {var_name}_data[] = {{"]
    for i in range(0, size, 16):
        chunk = data[i:i+16]
        hex_str = ", ".join(f"0x{b:02x}" for b in chunk)
        if i + 16 < size:
            hex_str += ","
        out.append("    " + hex_str)
    out.append("};")
    return "\n".join(out)

# 1. LogoImageData.h
logo_path = r"F:\RockFIX\OthersFIX\Source\Resources\Images\othersfix_logo.png"
logo_c = file_to_c_array(logo_path, "othersFixLogoPng")
logo_h_content = f"""#pragma once
#include <cstddef>

{logo_c.replace("othersFixLogoPng_size", "othersFixLogoPngSize").replace("othersFixLogoPng_data", "othersFixLogoPngData")}
"""
with open(r"F:\RockFIX\OthersFIX\Source\UI\LogoImageData.h", "w") as f:
    f.write(logo_h_content)

# 2. OthersIconImages.h
icons_dir = r"F:\RockFIX\OthersFIX\Source\Resources\Icons"
icon_names = ["piano", "organ", "strings", "synth_pad", "synth_lead"]

icon_c_blocks = []
getters = []

for name in icon_names:
    p = os.path.join(icons_dir, f"{name}.png")
    c_arr = file_to_c_array(p, name)
    icon_c_blocks.append(c_arr)
    getters.append(f"""    static juce::Image get_{name}()
    {{
        static juce::Image img = juce::ImageFileFormat::loadFrom({name}_data, {name}_size);
        return img;
    }}""")

icons_h_content = f"""#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstddef>

namespace OthersFixUI
{{

{chr(10).join(icon_c_blocks)}

class OthersIconImages
{{
public:
{chr(10).join(getters)}
}};

}} // namespace OthersFixUI
"""

with open(r"F:\RockFIX\OthersFIX\Source\Common\OthersIconImages.h", "w") as f:
    f.write(icons_h_content)

print("Headers OthersIconImages.h and LogoImageData.h generated!")
