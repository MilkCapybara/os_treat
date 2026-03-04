# 回测引擎快速入门

## 5分钟快速开始

### 1. 准备测试数据（已完成）

系统已包含两个测试数据集：
- `data/test_backtest.csv` - 10条简单测试数据
- `data/backtest_data.csv` - 20条完整测试数据

### 2. 启用回测模式

编辑 `config.ini`，找到 `[backtest]` 段：

```ini
[backtest]
backtest_mode = 1                          # 改为1启用回测
backtest_csv_file = data/backtest_data.csv # CSV文件路径
backtest_speed = 1.0                       # 回放速度（1.0=原速）
```

### 3. 运行回测

```bash
./hft_simulator
```

### 4. 观察输出

你会看到：
```
[INFO] Initializing backtest mode
[INFO] Loading backtest data from: data/backtest_data.csv
[INFO] Loaded 20 valid entries from 21 lines
[INFO] Starting backtest replay with speed 1.0x
[INFO] Backtest replay progress: 10% (2/20)
[INFO] Backtest replay progress: 20% (4/20)
...
[INFO] Backtest replay completed: 20 entries replayed
```

### 5. 切换回模拟模式

编辑 `config.ini`：
```ini
backtest_mode = 0  # 改回0
```

## 常用配置

### 快速回测（10倍速）
```ini
backtest_mode = 1
backtest_speed = 10.0
```

### 超快回测（100倍速）
```ini
backtest_mode = 1
backtest_speed = 100.0
```

### 使用自定义数据
```ini
backtest_mode = 1
backtest_csv_file = /path/to/your/data.csv
backtest_speed = 1.0
```

## CSV数据格式

最简单的格式：
```csv
timestamp,symbol,price,bid_price,ask_price,bid_volume,ask_volume
1609459200000000,AAPL,100.00,99.99,100.01,500,450
1609459201000000,AAPL,100.50,100.49,100.51,520,430
```

### 字段说明
- `timestamp`: 微秒时间戳（Unix时间 × 1000000）
- `symbol`: 股票代码（如AAPL）
- `price`: 最新价
- `bid_price`: 买一价
- `ask_price`: 卖一价
- `bid_volume`: 买一量
- `ask_volume`: 卖一量

## 生成时间戳

### Python
```python
import time
timestamp = int(time.time() * 1000000)  # 微秒
```

### Excel/Google Sheets
```
=(A2-DATE(1970,1,1))*86400*1000000
```
其中A2是日期时间单元格

## 常见问题

### Q: 回测速度太慢？
A: 增加 `backtest_speed` 值，如 `10.0` 或 `100.0`

### Q: 找不到CSV文件？
A: 使用绝对路径，如 `/Users/xxx/data.csv`

### Q: 数据没有被处理？
A: 检查策略的 `symbol` 是否与CSV中的匹配

### Q: 如何验证回测正确？
A: 查看日志中的 "Backtest replay completed" 消息

## 答辩演示建议

### 演示1: 模式对比
1. 运行模拟模式30秒，记录结果
2. 切换到回测模式，使用相同配置
3. 对比两种模式的策略表现

### 演示2: 速度控制
1. 使用1x速度回测，展示实时回放
2. 使用10x速度回测，展示快速验证
3. 使用100x速度回测，展示大数据处理

### 演示3: 真实数据
1. 准备一段真实市场数据（如1小时）
2. 展示策略在真实数据上的表现
3. 分析盈亏、交易频率等指标

## 数据来源建议

### 免费数据源
- Yahoo Finance API
- Alpha Vantage
- IEX Cloud (免费额度)
- Polygon.io (免费额度)

### 数据转换示例（Python）
```python
import pandas as pd
import yfinance as yf

# 下载数据
df = yf.download('AAPL', start='2024-01-01', end='2024-01-02', interval='1m')

# 转换格式
df['timestamp'] = (df.index.astype('int64') // 10**3)  # 微秒
df['symbol'] = 'AAPL'
df['bid_price'] = df['Low']
df['ask_price'] = df['High']
df['bid_volume'] = df['Volume'] // 2
df['ask_volume'] = df['Volume'] // 2

# 选择列
output = df[['timestamp', 'symbol', 'Close', 'bid_price', 'ask_price', 'bid_volume', 'ask_volume']]
output.columns = ['timestamp', 'symbol', 'price', 'bid_price', 'ask_price', 'bid_volume', 'ask_volume']

# 保存
output.to_csv('data/backtest_data.csv', index=False)
```

## 性能参考

| 数据量 | 内存占用 | 加载时间 | 推荐速度 |
|--------|----------|----------|----------|
| 1000条 | ~80KB | <1ms | 1x-10x |
| 1万条 | ~800KB | ~10ms | 10x-100x |
| 10万条 | ~8MB | ~100ms | 100x |
| 100万条 | ~80MB | ~1s | 100x |

## 下一步

1. 阅读完整文档：`docs/BACKTEST.md`
2. 准备自己的历史数据
3. 调整策略参数进行优化
4. 记录回测结果用于论文

## 技术支持

如遇问题，检查：
1. 日志文件 `logs/` 目录
2. CSV格式是否正确
3. 文件路径是否存在
4. 时间戳是否为微秒级

祝回测顺利！
