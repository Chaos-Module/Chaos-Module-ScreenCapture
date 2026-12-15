# 截屏与录屏

CH-CAP-001..004。面向 P67 3.101.043 和 4.103.053，各固件需配套 Core。使用 Chaos Cube 的 208 字节扩展宿主，由后台工作任务提供 336×480 BGR 帧。仅在用户点击后采集。支持直接截屏、等待遮盖熄屏、取消、BMP / PNG 及 GIF / APNG。录屏以实际帧数结束，写入时暂存，成功后改名。

经项目权利人授权，移入 WenHuaYiYang/Chaos-Module b2dcd6b9 的 capture_format.rs 和 capture_settings.rs 中的数据结构、解析器。沿用 CAP2/CAP3、旧截图和录屏文件名、GIF 调色板、LZW、差分帧和静帧合并。旧 Cube 三字节配置升级时将原来的路径同时用于截图和录屏。录制最多 5 分钟或 16 MiB。APNG 仍存完整帧。

主仓运行 `python tests/run_native_checks.py` 和 `python tests/test_file_image.py`。

0.3.1 在提供 228 字节扩展的 P67 Core 上将两套偏好同步给灵动点。截屏目录、截屏格式、录屏目录和录屏格式独立存储，保存失败会恢复原来的快捷操作偏好。关闭模块后，灵动点不能继续发起新的录制或截屏。

0.4.0 将「管理录屏」「管理截屏」与两套设置分开。列表合并日志和媒体目录，预览 PNG 和 BMP，删除须经系统确认并回到原列表。删除末页最后一项后回到最近的非空页。
