# 回测引擎使用指南

## 概述

回测引擎允许系统从CSV文件读取历史行情数据并按时间顺序回放，用于验证交易策略在真实市场数据上的表现。

## 功能特性

- **CSV数据加载**: 支持从CSV文件加载历史行情数据
- **时间精确回放**: 按原始时间戳间隔回放数据
- **速度控制**: 支持1x、10x、100x等倍速回放
- **进度跟踪**: 实时显示回放进度（每10%）
- **动态扩容**: 支持大文件加载（自动扩容）
- **无缝集成**: 与现有架构完全兼容，策略无需修改

## 配置说明

在 `config.ini` 文件的 `[backtest]` 段配置回测参数：

```ini
[backtest]
# 回测模式 (0=模拟, 1=回测)
backtest_mode = 1

# 回测数据文件路径
backtest_csv_file = data/backtest_data.csv

# 回放速度倍数 (1.0=原速, 10.0=10倍速)
backtest_speed = 1.0
```

### 参数说明

- **backtest_mode**:
  - `0` = 模拟模式（使用随机游走生成数据）
  - `1` = 回测模式（从CSV文件读取数据）

- **backtest_csv_file**: CSV文件路径（相对或绝对路径）

- **backtest_speed**: 回放速度倍数
  - `1.0` = 原速回放（保持原始时间间隔）
  - `10.0` = 10倍速回放
  - `100.0` = 100倍速回放

## CSV文件格式

### 标准格式

```csv
timestamp,symbol,price,bid_price,ask_price,bid_volume,ask_volume
1609459200000000,AAPL,132.69,132.68,132.70,500,450
1609459200100000,AAPL,132.71,132.70,132.72,520,430
```

### 字段说明

| 字段 | 类型 | 说明 |
|------|------|------|
| timestamp | uint64 | 微秒级Unix时间戳 |
| symbol | string | 股票代码（最多7个字符） |
| price | double | 最新成交价 |
| bid_price | double | 买一价 |
| ask_price | double | 卖一价 |
| bid_volume | int | 买一量 |
| ask_volume | int | 卖一量 |

### 数据要求

- 第一行必须是表头
- 时间戳建议递增（非强制）
- 价格必须大于0
- 成交量必须大于等于0
- 无效行会被跳过并记录警告

## 使用示例

### 1. 准备数据

创建CSV文件 `data/backtest_data.csv`：

```bash
mkdir -p data
cat > data/backtest_data.csv << 'EOF'
timestamp,symbol,price,bid_price,ask_price,bid_volume,ask_volume
1609459200000000,AAPL,132.69,132.68,132.70,500,450
1609459200100000,AAPL,132.71,132.70,132.72,520,430
1609459200200000,AAPL,132.68,132.67,132.69,510,440
EOF
```

### 2. 配置回测模式

编辑 `config.ini`：

```ini
[backtest]
backtest_mode = 1
backtest_csv_file = data/backtest_data.csv
backtest_speed = 1.0
```

### 3. 运行回测

```bash
./hft_simulator
```

### 4. 查看输出

系统会显示：
- "Initializing backtest mode" - 确认进入回测模式
- "Loaded X valid entries from Y lines" - 数据加载统计
- "Starting backtest replay with speed Xx" - 回放开始
- "Backtest replay progress: X%" - 回放进度
- "Backtest replay completed: X entries replayed" - 回放完成

## 性能考虑

### 内存使用

- 每条数据约80字节
- 100万条数据约80MB内存
- 初始容量10000条，自动扩容

### 回放速度

- **1x速度**: 适合观察策略实时行为
- **10x速度**: 适合快速验证策略逻辑
- **100x速度**: 适合大规模数据回测

### 建议

- 小数据集（<10万条）：使用1x-10x速度
- 中等数据集（10万-100万条）：使用10x-100x速度
- 大数据集（>100万条）：考虑分批回测

## 与模拟模式对比

| 特性 | 模拟模式 | 回测模式 |
|------|----------|----------|
| 数据来源 | 随机游走生成 | CSV历史数据 |
| 行情线程数 | 可配置（1-N） | 固定1个 |
| 时间控制 | 固定间隔 | 按原始时间戳 |
| 速度控制 | 不支持 | 支持倍速 |
| 可重复性 | 不可重复 | 完全可重复 |
| 适用场景 | 压力测试、性能测试 | 策略验证、历史回测 |

## 故障排查

### 问题：无法加载CSV文件

**错误信息**: "Cannot open backtest CSV file"

**解决方案**:
- 检查文件路径是否正确
- 确认文件存在且有读取权限
- 使用绝对路径或相对于可执行文件的路径

### 问题：没有有效数据

**错误信息**: "No valid entries loaded from CSV file"

**解决方案**:
- 检查CSV格式是否正确
- 确认有表头行
- 检查数据字段是否完整
- 查看日志中的警告信息

### 问题：回放速度不符合预期

**现象**: 回放太快或太慢

**解决方案**:
- 检查 `backtest_speed` 配置
- 确认CSV中时间戳间隔合理
- 考虑系统负载影响

## 扩展建议

### 数据转换

如果有其他格式的历史数据，可以编写脚本转换为标准CSV格式：

```python
import pandas as pd

# 读取原始数据
df = pd.read_csv('original_data.csv')

# 转换为标准格式
df['timestamp'] = (df['datetime'].astype('int64') // 10**3)  # 转为微秒
df = df[['timestamp', 'symbol', 'price', 'bid_price', 'ask_price', 'bid_volume', 'ask_volume']]

# 保存
df.to_csv('data/backtest_data.csv', index=False)
```

### 多文件回测

可以修改代码支持多个CSV文件的连续回测：

```c
// 伪代码
for (int i = 0; i < num_files; i++) {
    backtest_load_csv(loader, files[i]);
}
```

### 实时数据录制

可以添加功能将模拟模式的数据录制为CSV，用于后续回测：

```c
// 在market_data_generator中添加
fprintf(csv_file, "%lu,%s,%f,%f,%f,%d,%d\n",
        tick.timestamp, tick.symbol, tick.price, ...);
```

## 技术实现

### 核心组件

- **BacktestLoader**: 数据加载和管理
- **BacktestContext**: 回测线程上下文
- **backtest_data_generator**: 回测数据生成线程

### 时间控制算法

```c
uint64_t elapsed_real = get_timestamp_us() - start_time;
uint64_t elapsed_sim = (current_ts - first_ts) / speed_multiplier;
if (elapsed_sim > elapsed_real) {
    usleep(elapsed_sim - elapsed_real);
}
```

这确保了回放速度精确控制，同时避免CPU空转。

### 数据流

```
CSV文件 → BacktestLoader → backtest_data_generator → MarketDataQueue → 策略线程
```

策略线程无需任何修改，完全透明。

## 总结

回测引擎为系统提供了使用真实历史数据验证策略的能力，是从学术项目向实用工具演进的重要一步。通过简单的配置切换，即可在模拟模式和回测模式之间无缝切换。
