import json
import copy
import re

def extract_hex_from_c_file(file_path):
    with open(file_path, 'r') as file:
        content = file.read()

    # Match hexadecimal numbers in braces
    hex_pattern = re.compile(r'{\s*(0x[0-9A-Fa-f]+(?:\s*,\s*0x[0-9A-Fa-f]+)*)\s*}')
    matches = hex_pattern.findall(content)

    # Extract and save hexadecimal numbers into array
    hex = []
    for match in matches:
        # Split the matched string & remove extra spaces
        numbers = match.split(',')
        # Convert the string into numbers
        hex.extend([int(num.strip(), 16) for num in numbers])

    return hex


diff_index = []
# Calculate ISP param difference
def calculate_differences(offset_limit, array1, array2):
    diff_index.clear()
    differences = []
    offset = 0
    for i in range(len(array1)):
        offset += 1
        if array1[i] != array2[i] or offset == offset_limit:
            if (i == 0):
                # When first element is different, offset index should be 0
                offset = 0
            diff_index.append(i)
            differences.append(array2[i])
            offset = 0

    return differences


# Save meta ISP param
def save_meta_isp_param(array, param_name, filename):
    formatted_array = ', '.join(f'0x{num:X}' for num in array)
    formatted_string = f'{{{formatted_array}}};'

    line_break = '\r\n\r\n'
    include_str = '#include \"stdint.h\"'
    prefix = 'uint8_t ' + param_name + '[] = '
    suffix = 'uint32_t ' + param_name + '_len = sizeof(' + param_name + ');'

    formatted_string = include_str + line_break + prefix + formatted_string + line_break + suffix
    with open(filename, 'w') as file:
        file.write(formatted_string)


# Save diffrence array to file
def save_differences(diff_offset, diff_value, param_name, is_rgb, filename):
    formatted_offset = ', '.join(f'0x{num:X}' for num in diff_offset)
    formatted_offset_str = f'{{{formatted_offset}}};'
    formatted_value = ', '.join(f'0x{num:X}' for num in diff_value)
    formatted_value_str = f'{{{formatted_value}}};'

    line_break = '\r\n\r\n'
    include_str = '#include \"stdint.h\"'
    if (is_rgb  == 1):
        prefix_offset = 'uint8_t ' + param_name + '_offset[] = '
    else:
        prefix_offset = 'uint16_t ' + param_name + '_offset[] = '

    predix_value = 'uint8_t ' + param_name + '_value[] = '

    suffix = 'uint32_t ' + param_name + '_len = sizeof(' + param_name + '_value);'

    formatted_string = include_str + line_break + prefix_offset + formatted_offset_str
    formatted_string = formatted_string + line_break + predix_value + formatted_value_str
    formatted_string = formatted_string + line_break + suffix
    with open(filename, 'w') as file:
        file.write(formatted_string)


# Get Isp param from .c
file_path = 'input_ir_face_param.c'
ir_face_isp_array = extract_hex_from_c_file(file_path)

file_path = 'input_ir_palm_param.c'
ir_palm_isp_array = extract_hex_from_c_file(file_path)

file_path = 'input_rgb_param.c'
rgb_isp_array = extract_hex_from_c_file(file_path)

print("ir face len:", len(ir_face_isp_array))
print("ir palm len:", len(ir_palm_isp_array))
print("rgb len:", len(rgb_isp_array))

# Save IR face ISP param to file
meta_ir_param_name = "isp_param_ir_face"
save_meta_isp_param(ir_face_isp_array, meta_ir_param_name, "ir_face_param.c")


# Calculate IR palm ISP param diff array to IR face ISP param
differences = calculate_differences(65535, ir_face_isp_array, ir_palm_isp_array)

diff_offset = copy.deepcopy(diff_index)
diff_value = copy.deepcopy(differences)

diff_offset[0] = diff_index[0]
diff_value[0] = differences[0]

for i in range(1, len(differences)):
    diff_offset[i] = diff_index[i] - diff_index[i-1]
    diff_value[i] = differences[i]

ir_palm_param_name = 'isp_palm_diff'
save_differences(diff_offset, diff_value, ir_palm_param_name, 0, 'ir_palm_param.c')


# Calculate RGB ISP param diff array to IR face ISP param
differences = calculate_differences(255, ir_face_isp_array, rgb_isp_array)

diff_offset = copy.deepcopy(diff_index)
diff_value = copy.deepcopy(differences)

diff_offset[0] = diff_index[0]
diff_value[0] = differences[0]

for i in range(1, len(differences)):
    diff_offset[i] = diff_index[i] - diff_index[i-1]
    diff_value[i] = differences[i]

rgb_param_name = 'isp_rgb_diff'
save_differences(diff_offset, diff_value, rgb_param_name, 1, 'rgb_param.c')


