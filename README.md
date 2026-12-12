# 截屏与录屏

CH-CAP-001..003，Figma 80:1335、80:1363。主页面、遮盖熄屏等待、录屏控制和路径/格式设置。采集、编码、60秒超时、文件管理需媒体服务。

Apache-2.0。使用主仓 sdk/include/cube_plugin.h。主机检查命令为 `clang -Wall -Wextra -Werror -I../../sdk/include tests.c -o /tmp/screen_capture && /tmp/screen_capture`。

开发中，仅主机模型测试。缺少已核验的目标适配器，构建器禁止打包。

`src/encoder.h` 接受带行跨度的 BGR888 完整帧和同步写入器。BMP/PNG 保留颜色，GIF 使用 RGB332 固定调色板，APNG 在打开流时需要帧数。PNG 使用无压缩块，GIF 定期重置字典，尚未针对设备吞吐优化。未接入固件采集。运行 `python3 test_encoder.py` 通过 Pillow 验证像素、行填充、多帧顺序和时长。
