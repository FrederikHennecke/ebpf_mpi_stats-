# Extended Berkley Packet Filter MPI Stats

This is a small project to show, how to develop a eBPF tool. This tool can show the communication between local MPI processes. There is also an example MPI program in this repository which is used to test the eBPF tool.
The File `BerkleyPacketFilter.pdf` is the report for this project.

## Getting Started

### Dependencies

* Linux Kernel >= 4.16
* Python
* BCC

### Installing

* Clone this git
* Thats all, you can now start

### Executing program

```
sudo python3 ebpf_mpi_stats.py
```
