


shell:-
Implemented a custom reveal builtin to list files in the current directory (similar to ls).

Used opendir() and readdir() from <dirent.h> to iterate through directory entries.

Added option to hide/show hidden files (. and ..) based on conditions.

Implemented dynamic memory allocation for storing file names:

Used malloc() and realloc() to handle variable number of files.

Stored each file name with a safe strdup() (custom wrapper strdup_safe).

After collecting file names, applied ASCII lexicographic sorting:

Used qsort() from <stdlib.h>.

Defined a custom compare function cmp() that calls strcmp() on file names.

Supported two display modes:

Long line mode → each file printed on a new line.

Compact mode → files printed in a single line, separated by spaces.

Ensured proper memory cleanup after usage:

Freed every string allocated for file names.

Freed the overall names[] array at the end.

Added error handling for directory access and allocation failures.






neyworking:-

Connection Management

3-way handshake for establishing connections

4-way handshake for graceful termination

 Reliable Data Transfer

Data broken into 1024-byte segments

Sliding window protocol for multiple in-flight packets

Cumulative ACKs to improve efficiency

Timeout + retransmission for lost packets

Flow Control

Receiver advertises available buffer space (window_size)

Sender respects receiver’s advertised window

Logging (Debug Mode)

Enable verbose logging by setting:

export RUDP_LOG=1


Logs are saved to:

client_log.txt

server_log.txt

Example log entry:

[2025-09-11 21:10:15.123456] [LOG] SND DATA SEQ=1025 LEN=1024

Packet Loss Simulation

Test retransmission logic by adding a loss_rate (e.g., 0.2 = 20% packets dropped).

xv6:-

Custom Scheduler Implementation:
Added multi-policy scheduler in kernel/proc.c with support for FCFS and CFS, selected by compile-time flags.

Process Fields Extended:
Added fields to struct proc in kernel/proc.h for scheduling metadata including ctime, nice, weight, vruntime, runtime_slice_start, and slice_end_tick.

CFS Scheduler Logic:
Implemented dynamic time slice calculation, vruntime tracking, and process selection based on minimal virtual runtime.

FCFS Scheduler Logic:
Implemented earliest creation time based scheduling.

Timer Interrupt Modifications (if applicable):
(If implemented) Modified timer interrupt in kernel/trap.c for enforcing preemption based on assigned time slices.

Makefile Updates:
Added compile flags -DFCFS and -DCFS based on SCHEDULER variable to build corresponding scheduler code.



Build xv6 with a chosen scheduler:

For FCFS scheduler:

text
make clean
make qemu SCHEDULER=FCFS
For CFS scheduler:

text
make clean
make qemu SCHEDULER=CFS
For Default round-robin:

text
make clean
make qemu



Boot xv6 in QEMU:

The kernel boots, and you will see shell prompt $.


Custom Multi-Policy Scheduler:
Implemented a scheduler function supporting FCFS, CFS, and default round-robin selected via SCHEDULER macro during build.

Extended Process Structure:
Added fields ctime, nice, weight, vruntime, runtime_slice_start, slice_end_tick for advanced scheduling metadata.

CFS Details:

Dynamic time slice calculation based on runnable process count.

Process selection by minimal virtual runtime to ensure fairness.

Virtual runtime normalization to prevent overflow.

FCFS Details:
Scheduling process with the earliest creation time first.

Timer Interrupt Changes:
(If implemented) Modified timer interrupt handler to enforce preemption based on time slice expiration.

Makefile Updates:
Added flags -DFCFS or -DCFS to compile respective schedulers based on the SCHEDULER environment variable.