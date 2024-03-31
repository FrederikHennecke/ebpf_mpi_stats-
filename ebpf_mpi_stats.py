#!/usr/bin/env python
# @lint-avoid-python-3-compatibility-imports
#
# ebpf_mpi_stats Show communication between local MPI processes
#
# USAGE: ebpf_mpi_stats.py
#
# Written as a basic example of counting an event.
#
# Copyright (c) 2024 Frederik Hennecke.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# 31-03-2024   Frederik Hennecke   Created this.

from __future__ import print_function
import argparse
from typing import List
from bcc import BPF

def fix_list(lst: List[List], num_of_processes: int):
    # find ranks for each process
    mp = {}
    for tup in lst:
        if tup[3] == "MPI_Finalize":
            mp[tup[2]] = tup[1]

    # set rank in MPI_Init
    cnt = 1
    for i, tup in enumerate(lst):
        if tup[3] == "MPI_Init" and tup[1] == 0 and mp[tup[2]] != 0:
            lst[i][1] = mp[tup[2]]
            cnt += 1
            if cnt == num_of_processes:
                return lst

    return lst


def print_graph(lst: List[List]):
    print("-------------------------")
    num_of_processes = max(lst, key=lambda x: x[1])[1] + 1
    lst = fix_list(lst, num_of_processes)
    lst.sort(key=lambda element: (element[0], element[1]))
    funcs = ["-"]*num_of_processes
    print("Ranks: " + "  \t".join("%18d" % k for k in range(num_of_processes)))
    print("Time \t Action")
    for i, tup in enumerate(lst):
        funcs[tup[1]] = tup[3]
        if funcs[tup[1]] == "MPI_Send":
            funcs[tup[1]] += " to %d" % tup[4]
        elif funcs[tup[1]] == "MPI_Recv":
            funcs[tup[1]] += " from %d" % tup[4]

        print("%.04f  " % (tup[0]), end="")
        print("  ".join("%20s" % k for k in funcs))

        if -1 < tup[4] < num_of_processes and funcs[tup[4]] == "MPI_Send from %d" % tup[1]:
            funcs[tup[4]] = "-"
        if -1 < tup[4] < num_of_processes and funcs[tup[4]] == "MPI_Recv from %d" % tup[1]:
            funcs[tup[4]] = "-"



examples = """


"""

parser = argparse.ArgumentParser(description="Trace MPI calls",
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=examples)
parser.add_argument("-p", "--pid", type=int,
                    help="id of the process to trace (optional)", default=-1)
parser.add_argument("-b", "--binary", type=str,
                    help="path to the binary of OpenMPI", default=r"/usr/lib64/openmpi/lib/libmpi.so") # path to MPI binary
args = parser.parse_args()

# list of MPI functions
lst_funcs = ["Init", "Scatter", "Send", "Recv", "Bcast", "Reduce", "Allreduce", "Barrier", "Finalize"]

# read c file for most of the functionality and save in bpf_text
with open('test.c') as f:
    bpf_text = f.read()

# templates for the probes
cnt_func = """
int cnt_{name}(struct pt_regs *ctx){{
    return __cnt(ctx, {it}, -1);
}}
"""
cnt_func_comm = """
int cnt_{name}(struct pt_regs *ctx){{
    return __cnt(ctx, {it}, PT_REGS_PARM4(ctx));
}}
"""

# fill bpf_text with extra functions (one for each value in lst_funcs)
for it, s in enumerate(lst_funcs):
    if s == "Recv" or s == "Send":
        bpf_text += cnt_func_comm.format(name=s, it=it)
    else:
        bpf_text += cnt_func.format(name=s, it=it)

# load BPF program
b = BPF(text=bpf_text)


# attach probes
for s in lst_funcs:
    b.attach_uprobe(name=args.binary, sym="MPI_"+s, fn_name="cnt_"+s)
b.attach_uretprobe(name=args.binary, sym="MPI_Comm_rank", fn_name="cnt_Comm_rank")

# func for printing
lst_of_events = []
start = 0
def print_event(cpu, data, size):
    global start
    global lst_of_events
    event = b["events"].event(data)
    if start == 0:
            start = event.ts
    time_s = (float(event.ts - start)) / 1000000000
    print("%-18.9f %-8d %-6d %s %d" % (time_s, event.rank, event.pid, "MPI_" + lst_funcs[event.func], event.rec))
    lst_of_events += [[time_s, event.rank, event.pid, "MPI_" + lst_funcs[event.func], event.rec]]
    if lst_funcs[event.func] == "Finalize" and event.rank == 0:
        print_graph(lst_of_events)
        lst_of_events.clear()


# print continously
print("Tracing... Ctrl-C to end.")
b["events"].open_perf_buffer(print_event)
while 1:
    try:
        b.perf_buffer_poll()
    except ValueError:
        continue
    except KeyboardInterrupt:
        exit()
    