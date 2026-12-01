# Overview

`create_isp.py` 脚本用于 ISP 参数压缩

**实现方式**:

基于一个`meta ISP` 参数，计算其余 ISP 参数配置与其差值数组，并在实际加载时计算获得原 ISP 数组

> [!NOTE]
> 对于相近的 ISP 参数，如 IR 人脸和 IR 掌纹，可极大降低最终编译生成的 yoc.bin 大小
>
> 开发可结合自身实际使用场景，对代码实现进行自定义功能修改

<br>

# Configuration

在 project 的`yaml`文件中开启`CONFIG_ISP_COMPRESS`功能宏

```yaml
## ISP
CONFIG_ISP_COMPRESS: 1
```

<br>

# Execution

- 将需要进行 ISP 参数压缩的.c 放置于和`create_isp.py`脚本同级目录下
  - 本文档基于三份 ISP 参数进行参数压缩演示
    - IR FACE
    - IR PALM
    - RGB
- 修改 python 脚本中对应参数的 filepath

  ```python
    file_path = 'input_ir_face_param.c'
    ir_face_isp_array = extract_hex_from_c_file(file_path)

    file_path = 'input_ir_palm_param.c'
    ir_palm_isp_array = extract_hex_from_c_file(file_path)

    file_path = 'input_rgb_param.c'
    rgb_isp_array = extract_hex_from_c_file(file_path)
  ```

- 确定待输出 ISP 参数中变量名称以及文件名

  ```python
    meta_ir_param_name = "isp_param_ir_face"
    save_meta_isp_param(ir_face_isp_array, meta_ir_param_name, "ir_face_param.c")

    ir_palm_param_name = 'isp_palm_diff'
    save_differences(diff_offset, diff_value, ir_palm_param_name, 0, 'ir_palm_param.c')

    rgb_param_name = 'isp_rgb_diff'
    save_differences(diff_offset, diff_value, rgb_param_name, 1, 'rgb_param.c')
  ```

- 执行`python create_isp.py`命令，生成可用的 3 份 isp_param.c 文件
  - ir_face_param.c
  - ir_palm_param.c
  - rgb_param.c
- 替换旧版的 ISP.c 文件

> [!NOTE]
> 其中，`ir_face_param.c`完整的 IR FACE ISP 参数值
>
> `ir_palm_param.c`和`rgb_param.c`包含了两个数组`offset`和`value`，分别是相对于 IR FACE 的元素偏移索引，以及待更新的 ISP 值

<br>

# Code

以下为计算 ISP 参数的参考代码

```c
uint8_t isp_param_rgb[174025];
uint32_t isp_param_rgb_length;
extern uint32_t isp_rgb_diff_length;
extern uint8_t isp_rgb_diff_offset[];
extern uint8_t isp_rgb_diff_value[];

uint8_t isp_param_ir_palm[174025];
uint32_t isp_param_ir_palm_length;
extern uint32_t isp_palm_diff_length;
extern uint16_t isp_palm_diff_offset[];
extern uint8_t isp_palm_diff_value[];

void cvi_cal_isp_param()
{
    uint32_t offset = 0;

    isp_param_rgb_length = isp_param_ir_face_length;
    memcpy(isp_param_rgb, isp_param_ir_face, isp_param_ir_face_length);

    for (int i = 0; i < isp_rgb_diff_length; ++i) {
        offset += isp_rgb_diff_offset[i];
        isp_param_rgb[offset] = isp_rgb_diff_value[i];
    }

    offset = 0;
    isp_param_ir_palm_length = isp_param_ir_face_length;
    memcpy(isp_param_ir_palm, isp_param_ir_face, isp_param_ir_face_length);

    for (int i = 0; i < isp_palm_diff_length; ++i) {
        offset += isp_palm_diff_offset[i];
        isp_param_ir_palm[offset] = isp_palm_diff_value[i];
    }
    return;
}
```
