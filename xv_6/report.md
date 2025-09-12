Implementation Details

vRuntime Tracking: Each process maintains a vRuntime value that is incremented after every time slice proportional to the CPU time it consumed.

Scheduling Decision: At every scheduling tick, the scheduler checks all runnable processes and selects the one with the lowest vRuntime.

Logging: Added print statements inside the scheduler to show the PID, vRuntime, and the chosen process.

Comparison with Other Policies:

Round Robin (default): Processes are scheduled in cyclic order, without considering past CPU usage.

FCFS: Processes are scheduled in the order they arrive.

CFS (our implementation): Scheduler fairly distributes CPU time by picking the process with the least vRuntime.