# eipscanner_vendor 详细设计

CMake 构建包，目标为可链接至共享库的 C++20 静态库。锁定 [EIPScanner 提交](https://github.com/nimbuscontrols/EIPScanner/tree/12c89a57ec2e7449efb1348be52af10be9ef9701)，安装时保留上游 MIT 声明。

| 步骤 | 实现约束 |
|---|---|
| 获取 | CMakeLists.txt 固定提交，支持 FETCHCONTENT_SOURCE_DIR_EIPSCANNER 指定本地源码 |
| 准备 | 复制到构建目录，按原始快照应用 patches/io_timing.patch。补丁上下文不匹配终止配置，重复构建从干净副本开始 |
| 计时 | IOConnection 按单调时钟累计微秒，保留不足微秒的时间和发送周期余量 |
| 导出 | EIPScannerS 开启 PIC，安装头文件、库、许可和 CMake 导出目标 eipscanner_vendor::EIPScannerS |

设 elapsed 为本次计入的完整微秒数，基准时间仅推进 elapsed。以 64 位中间量计算 total = remainder + elapsed。发送周期 T 为协商后的 O→T API。T 大于零且 total ≥ T 时发送一次，余量更新为 total % T。T 为零时禁用周期发送并清空余量。接收超时按最近有效帧的单调时间戳判断。

补丁 io_lifecycle.patch 在固定长度不符时通知监听器，使反馈立即失效，同时保留上次有效帧的时间戳。SessionInfo 析构时捕获注销失败并记录英文警告。

验收覆盖不足一周期、刚好到期、跨多个周期及重复构建。检查连续五次 2.1 ms 轮询在 T=10 ms 时发送一次并保留 0.5 ms。
