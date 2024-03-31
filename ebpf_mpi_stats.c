#include <uapi/linux/ptrace.h>
#include <linux/sched.h>

BPF_PERF_OUTPUT(events);
BPF_HASH(rank, u32, u32);

struct data_t
{
    u32 pid;
    u64 ts;
    u32 func;
    u32 rank;
    int rec;
};

static int __cnt(struct pt_regs *ctx, int n, int rec) {
    struct data_t data = {};
    u64 pid_tgid = bpf_get_current_pid_tgid();
    data.pid = pid_tgid >> 32;
    
    data.ts = bpf_ktime_get_ns();
    data.func = n;
    u32 zero = 0;
    u32* comm_rank = rank.lookup_or_try_init(&data.pid, &zero);
    if(comm_rank==NULL)
        return 0;
    data.rank = *comm_rank;
    data.rec = rec;
    events.perf_submit(ctx, &data, sizeof(data));
    return 0;
}

void cnt_Comm_rank(struct pt_regs *ctx){
    u64 pid_tgid = bpf_get_current_pid_tgid();
    u32 pid = pid_tgid >> 32;
    u32 comm_rank;
    bpf_probe_read(&comm_rank, sizeof(comm_rank), (void *)PT_REGS_PARM2(ctx));
    rank.update(&pid, &comm_rank);
}
