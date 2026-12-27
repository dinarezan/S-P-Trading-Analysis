# S&P 500 Futures: Testing Technical Analysis Levels on Tick Data

Do popular price levels really make the market bounce or break out, or do we only remember the times they did?

This project tests that question on one year of S&P 500 E-mini (ES) futures tick data (February 2025 to February 2026, about 200 million regular-session ticks), using backtesting tools written in C++.

## What is tested

| Level or setup | Definition |
|---|---|
| Previous High, Low, Open, Close | Prices from an earlier session |
| Equilibrium | Midpoint of the session's high and low |
| Point of Control (POC) | Price with the most traded volume in a session |
| Value Area High and Low | Bounds of the price range holding 70% of session volume |
| Opening session POC | POC of 09:30 to 10:00 New York time |
| 15-minute volume POC | POC of the day's highest-volume 15-minute candle |
| Initial Balance breakout | Breakout from the 09:30 to 10:30 range |

Levels are tested as **rejection** trades (price bounces off the level) and **continuation** trades (price breaks through it), over grids of take-profit and stop-loss distances.

## How it works

1. **Export:** raw tick files are converted to New York time and filtered to regular trading hours.
2. **Level calculation:** separate programs compute daily levels, volume profiles and candles.
3. **Backtest:** every tick is replayed against the active levels. A level waits until price returns to it, then a trade opens with a fixed take-profit (TP) and stop-loss (SL).
4. **Evaluation:** each TP/SL pair gets a win rate and a net result in ticks (1 tick = 0.25 index points).

A win rate means little on its own. With fixed TP and SL, the break-even win rate before costs is `SL / (TP + SL)`. A 60% win rate still loses money if the stop is twice the size of the target.

## Example result: rejection at the RTH Value Area High

This test covers rejection trades from both directions at the regular trading hours (RTH) Value Area High. In both charts, rows are take-profit and columns are stop-loss, in ticks. The upper chart shows the win rate for each TP/SL pair, and the lower chart shows the net result in ticks.

![Win rate and profit in ticks for RTH VAH rejection](images/RTH_VAH_rejection.png)

**This is one of the best cases in my results.** Most of the other results are far less promising and are mostly losing trades, with win rates that are mostly not above 50%. I would not consider this level a reliable indicator for executing trades.

The full analysis is in [`Results/ES Results.xlsx`](Results/ES%20Results.xlsx).

## Conclusion

Indicators are persuasive on a chart. Scrolling back through history, it is easy to see price reacting to a level again and again. Testing every occurrence gives a much weaker picture than the eye suggests: levels work sometimes, but far less reliably than expected.

My interpretation is that the human mind finds a pattern when it wants to find one, and overlooks the cases where the pattern is absent. A trader who learns from the memorable examples can then lose money, or at best break even, when trading every signal.

This is a hypothesis drawn from the project. The backtest measures how price behaved at these levels, not how traders perceive them.

## Limitations

- **Fills:** entries are assumed to fill at the level price, even after an overnight gap.
- **Unresolved trades:** most backtests drop trades that reach neither TP nor SL by the end of the day.
- **No trading costs:** commissions and slippage are not included.
- **One year, one market:** there is no out-of-sample test.
- **Multiple testing:** with thousands of TP/SL combinations, the best ones can look good by chance.

## Repository layout

| Path | Contents |
|---|---|
| `raw_data_exporter.cpp` | Time zone conversion and session filtering |
| `*_exporter.cpp` | Level, volume profile and candle calculation |
| `backtesting_rejection.cpp` | Rejection backtest |
| `backtesting_continuation.cpp` | Continuation backtest |
| `backtesting_logging.cpp` | Backtest with a per-trade log |
| `IB_Breakout_*.cpp` | Initial Balance breakout strategies |
| `Levels/` | Calculated price levels |
| `Results/` | Win rate and profit grids, and an Excel summary |

## Running it

The raw tick data is not included in the repository. You need your own semicolon-separated files in the form `YYYYMMDDhhmmsssss;price;volume`.

```bash
g++ -O2 -std=c++17 raw_data_exporter.cpp -o raw_data_exporter
g++ -O2 -std=c++17 backtesting_rejection.cpp -o backtesting_rejection
```

Input paths, level files and trade direction are set as constants in the source files. Paths use Windows separators, and the full backtest needs about 5 GB of RAM.

## Tech

C++17, custom tick-by-tick backtesting, volume profile analysis, Excel for summaries.

---

*This is a research project, not financial advice.*
