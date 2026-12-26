# Benchmark Results

Measured in December 2026 on a cloud computer with Python 3.13 and `dd` 0.6.0, by running the scripts in `benchmarks/`. "Explicit" is the plain checker.

## Ring

`run_benchmarks.py` builds rings of growing size and checks `AF p`:

```
$ python benchmarks/run_benchmarks.py
n=20 BDD result: True time: 0.0245s peak KB: 326.7
n=20 Explicit result: True time: 0.0011s peak KB: 7.0

n=200 BDD result: True time: 1.4926s peak KB: 20353.8
n=200 Explicit result: True time: 0.0499s peak KB: 31.5

n=1000 BDD result: True time: 48.0610s peak KB: 409813.4
n=1000 Explicit result: True time: 2.8808s peak KB: 197.8
```

The plain checker is about 17 times as fast on the largest ring and needs far less memory. An earlier run on another machine took 95.6 and 4.6 seconds. The script also tracks memory while it times, which slows both checkers down.

## Any state can follow any other

`dense_graph.py` checks `AF p` on systems with every possible step:

```
$ python benchmarks/dense_graph.py
n=64 transitions: 4096 diagram nodes: 1
n=64 BDD result: False build: 313.2ms check: 0.15ms
n=64 Explicit result: False build: 0.6ms check: 0.10ms

n=128 transitions: 16384 diagram nodes: 1
n=128 BDD result: False build: 1529.1ms check: 0.17ms
n=128 Explicit result: False build: 2.2ms check: 0.33ms

n=256 transitions: 65536 diagram nodes: 1
n=256 BDD result: False build: 7069.6ms check: 0.20ms
n=256 Explicit result: False build: 8.4ms check: 1.16ms
```

The diagram never grows, so the BDD check takes about the same time at every size, while the plain check slows down. Building the diagram one step at a time costs much more than that saves.

## Variable order

`variable_order.py` compares two orders of the state bits on a chain:

```
$ python benchmarks/variable_order.py
n=16 default order: True time: 0.0022s
n=16 reversed order: True time: 0.0017s

n=64 default order: True time: 0.0242s
n=64 reversed order: True time: 0.0213s
```

The script runs the default order first, so that one also pays for warming up. In twelve runs that switched between the two, the typical times at 64 states were 20.7 and 20.4 milliseconds. On this system, reversing the bits makes no real difference.
