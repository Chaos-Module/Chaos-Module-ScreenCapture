# 截屏与录屏

CH-CAP-001..003，Figma 80:1335、80:1363。主页面、遮盖熄屏等待、录屏控制和路径/格式设置。采集、编码、60秒超时、文件管理需媒体服务。

Apache-2.0。使用主仓 sdk/include/cube_plugin.h。主机检查命令为 `clang -Wall -Wextra -Werror -I../../sdk/include tests.c -o /tmp/screen_capture && /tmp/screen_capture`。

开发中，仅主机模型测试。缺少已核验的目标适配器，构建器禁止打包。
