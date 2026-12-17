# ethernet_ip_hardware 详细设计

C++20。plugins.xml 注册 ethernet_ip_hardware/EthernetIpSystem，基类为 hardware_interface::SystemInterface。

## EthernetIpSystem

include/ethernet_ip_hardware/ethernet_ip_system.hpp 声明成员，src/ethernet_ip_system.cpp 实现生命周期。完整 ConnectionConfig 按值保存，std::optional<Scanner> 原位构造，另持有绑定列表、输出区及诊断句柄。

| 回调 | 动作 | 失败处理 |
|---|---|---|
| on_init | 调用基类，读取硬件描述 | 无法初始化返回 ERROR |
| on_configure | 读取 device_config、connection、ip_address、rpi_us、feedback_timeout_ms，要求正 RPI 且超时大于 RPI。构建临时配置及绑定，成功再替换 | 捕获异常，记录参数位置，返回 ERROR |
| on_activate | 重置有效标志和输出区，scanner_.emplace(config_) | 构造失败记录原因，返回 ERROR |
| on_deactivate | 清除有效标志，reset 释放连接 | 保留配置供再次激活 |
| on_cleanup、on_error、on_shutdown | 先释放连接，再释放绑定和配置，允许重复清理 | 清理过程记录错误 |

## InterfaceBinding

interface_binding.hpp 中的 StateBinding、CommandBinding 保存接口句柄、字段描述以及 scale、bias。按 gpio、joint、sensor 遍历 double 接口，sensor 仅声明状态。命令查 output，状态查 input，field 省略时同名匹配。配置时拒绝缺失字段、重复写入同一位区间及无效缩放。周期内直接使用已解析的绑定。

| 方向 | 转换 |
|---|---|
| 状态 | raw × scale + bias |
| 命令 | (command − bias) / scale |

scale 默认 1 且非零，bias 默认 0。source=driver 的状态接口独立绑定 connected、feedback_valid、feedback_age_ms。connected 反映 Class 1 I/O 连接状态，显式 TCP 会话关闭后仍可为 1。判断周期反馈是否可用时读取 feedback_valid。首帧前年龄为 NaN。

## 周期与失效处理

```mermaid
flowchart LR
  P[poll] --> V{反馈有效}
  V -->|是| D[解码并更新状态]
  V -->|否| I[按 set_nan_on_loss 保留或置 NaN]
  D --> S[更新诊断]
  I --> S
  S --> F{反馈有效}
  F -->|是| W[读取命令并编码]
  F -->|否| Z{zero_output_on_timeout}
  Z -->|true| C0[提交全零帧]
  Z -->|false| K[保持上次提交帧]
  W --> C[整帧提交]
```

- set_nan_on_loss 默认 true，显式关闭时保留上次输入。启用时，首帧前、反馈无效和停用期间，全部 Assembly 输入映射写入 NaN，有效帧恢复时重新解码。驱动诊断状态和命令独立处理。
- read() 无新帧时按时间戳判定，连接丢失时先清有效标志。底层异常在回调边界捕获，记录英文错误并返回 ERROR。
- write() 逐字段编码，全部成功才提交。编码失败返回 ERROR，禁止提交半帧。首次连接和未映射字节使用原始零。反馈无效时，硬件参数 zero_output_on_timeout 默认 false，协议栈继续发送最后提交的完整帧。true 时提交全零帧。激活与恢复均保留控制器命令，反馈恢复后按当前命令编码。连接关闭后返回 ERROR，通过生命周期重新激活。
- 同步模式随控制循环执行，detached 由硬件线程按 rw_rate 驱动。两者共用 read/write，内部不创建线程。先轮询后提交会引入到下次到期发送的等待，验证时分别记录轮询耗时与实际报文间隔。

## 连接服务

在 URDF 的 `<hardware>` 中可选填 `<param name="forward_open_mode">auto</param>`。省略时默认 auto。standard 只允许标准服务，large 强制 Large。配置阶段拒绝未知值及标准模式超长布局。详见[选择规则](interface.md#forward-open-服务选择)。
