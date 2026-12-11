#include "process_stat.h"
#include "proc_util.h"

#include "base/containers.h"
#include "state/raw_stats.h"
#include "sync.h"
#include "tracy/Tracy.hpp"

#include <algorithm>
#include <dirent.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>

// Read stat for a thread (or process) given explicit paths
static bool read_thread_stat(const int tid, const char *stat_path,
                             const char *comm_path, BumpArena &arena,
                             ProcessStat *out) {
  ProcessStat &stat = *out;
  stat.pid = tid;
  stat.comm = "";
  stat.wchan = "";
  stat.last_cpu = -1;
  stat.username = PersistentString{""};
  stat.io_read_bytes = 0;
  stat.io_write_bytes = 0;
  // Per-thread memory is not meaningful (statm is process-wide) and not shown,
  // so statm is not read here.
  stat.statm_resident = 0;

  FILE *stat_file = fopen(stat_path, "r");
  FILE *comm_file = fopen(comm_path, "r");
  if (!stat_file || !comm_file) {
    if (stat_file) fclose(stat_file);
    if (comm_file) fclose(comm_file);
    return false;
  }

  char stat_buf[512];
  if (!fgets(stat_buf, sizeof(stat_buf), stat_file)) {
    fclose(comm_file);
    fclose(stat_file);
    return false;
  }
  stat.read_time_ns = SteadyTimeDataPoint::now();
  char comm_buf[64];
  if (fgets(comm_buf, sizeof(comm_buf), comm_file)) {
    size_t len = strlen(comm_buf);
    if (len > 0 && comm_buf[len - 1] == '\n') {
      --len;
    }
    stat.comm = arena.alloc_string_copy(comm_buf, len);
  }

  fclose(comm_file);
  fclose(stat_file);

  return proc_util_parse_stat(stat_buf, "", out);
}

static bool read_process(const Pid pid, BumpArena &arena, ProcessStat *out,
                         UsernameResolver &usernames) {
  ZoneScoped;
  ZoneValue(pid);
  constexpr size_t PATH_BUF_SIZE = 64;

  char stat_filename[PATH_BUF_SIZE];
  snprintf(stat_filename, PATH_BUF_SIZE, "/proc/%d/stat", pid);

  char statm_filename[PATH_BUF_SIZE];
  snprintf(statm_filename, PATH_BUF_SIZE, "/proc/%d/statm", pid);

  char io_filename[PATH_BUF_SIZE];
  snprintf(io_filename, PATH_BUF_SIZE, "/proc/%d/io", pid);

  ProcessStat &stat = *out;
  stat.pid = pid;
  stat.comm = "";
  stat.cmdline = "";
  stat.wchan = "";
  stat.last_cpu = -1;
  stat.username = PersistentString{""};
  stat.io_read_bytes = 0;
  stat.io_write_bytes = 0;

  FILE *stat_file = fopen(stat_filename, "r");
  FILE *statm_file = fopen(statm_filename, "r");
  if (!stat_file || !statm_file) {
    if (stat_file) fclose(stat_file);
    if (statm_file) fclose(statm_file);
    return false;
  }

  // Read all files into buffers
  char stat_buf[512];
  char statm_buf[128];

  if (!fgets(stat_buf, sizeof(stat_buf), stat_file)) {
    fclose(statm_file);
    fclose(stat_file);
    return false;
  }
  stat.read_time_ns = SteadyTimeDataPoint::now();
  if (!fgets(statm_buf, sizeof(statm_buf), statm_file)) {
    fclose(statm_file);
    fclose(stat_file);
    return false;
  }

  fclose(statm_file);
  fclose(stat_file);

  // Resolve the owner from the status "Uid:" line (correct for non-dumpable
  // processes, whose /proc entries are owned by root).
  char status_filename[PATH_BUF_SIZE];
  snprintf(status_filename, PATH_BUF_SIZE, "/proc/%d/status", pid);
  uid_t uid = 0;
  if (FILE *status_file = fopen(status_filename, "r")) {
    char status_buf[1024];
    const size_t n = fread(status_buf, 1, sizeof(status_buf) - 1, status_file);
    status_buf[n] = '\0';
    fclose(status_file);
    proc_util_parse_status_uid(status_buf, &uid);
  }
  stat.username = usernames.resolve(uid);

  char comm_buf[64];
  proc_util_read_comm(pid, comm_buf, sizeof(comm_buf));
  if (comm_buf[0] != '\0') {
    stat.comm = arena.alloc_string_copy(comm_buf);
  }

  if (!proc_util_parse_stat(stat_buf, statm_buf, &stat)) {
    return false;
  }

  // Read /proc/[pid]/io (may fail due to permissions, that's OK)
  FILE *io_file = fopen(io_filename, "r");
  if (io_file) {
    char io_line[128];
    while (fgets(io_line, sizeof(io_line), io_file)) {
      proc_util_parse_io_line(io_line, &stat);
    }
    fclose(io_file);
  }

  char cmdline_buf[4096];
  const size_t cmdline_len =
      proc_util_read_cmdline(pid, cmdline_buf, sizeof(cmdline_buf));
  if (cmdline_len > 0) {
    stat.cmdline = arena.alloc_string_copy(cmdline_buf, cmdline_len);
  }

  return true;
}

static Array<ProcessStat> read_all_processes(BumpArena &result_arena,
                                             UsernameResolver &usernames) {
  ZoneScoped;
  DIR *proc_dir = opendir("/proc");
  if (!proc_dir) {
    fprintf(stderr, "Couldn't get a process list\n");
    return {};
  }

  LinkedList<Pid> pids = {};
  while (true) {
    const dirent *dir = readdir(proc_dir);
    if (!dir) {
      break;
    }

    const char *name = dir->d_name;
    char *str_end = nullptr;
    const long parsed_pid = strtol(name, &str_end, 10);
    if (parsed_pid <= 0 || parsed_pid > INT32_MAX || *str_end != '\0') {
      continue;
    }
    *pids.emplace_front(result_arena) = static_cast<Pid>(parsed_pid);
  }

  Array<ProcessStat> result =
      Array<ProcessStat>::create(result_arena, pids.size);
  const LinkedNode<Pid> *it = pids.head;
  ProcessStat *it_result = result.data;
  while (it) {
    if (read_process(it->value, result_arena, it_result, usernames)) {
      ++it_result;
    }
    it = it->next;
  }
  result.size = it_result - result.data;

  closedir(proc_dir);

  std::sort(result.begin(), result.end(),
            [](const ProcessStat &left, const ProcessStat &right) {
              return left.pid < right.pid;
            });

  return result;
}

// Reads /proc/stat for system-wide CPU stats
// Returns array where [0] = total, [1..n] = per-core
static Array<CpuCoreStat> read_cpu_stats(BumpArena &arena) {
  ZoneScoped;
  FILE *stat_file = fopen("/proc/stat", "r");
  if (!stat_file) {
    return {};
  }

  // Count CPU lines first (total + per-core)
  int num_cpus = 0;
  char line[256];
  while (fgets(line, sizeof(line), stat_file)) {
    if (strncmp(line, "cpu", 3) == 0 &&
        (line[3] == ' ' || (line[3] >= '0' && line[3] <= '9'))) {
      ++num_cpus;
    } else if (num_cpus > 0) {
      break; // CPU lines are at the top, stop when we hit non-CPU lines
    }
  }

  fseek(stat_file, 0, SEEK_SET);

  Array<CpuCoreStat> result = Array<CpuCoreStat>::create(arena, num_cpus);
  int idx = 0;
  while (fgets(line, sizeof(line), stat_file) && idx < num_cpus) {
    if (strncmp(line, "cpu", 3) != 0) {
      continue;
    }
    // Skip "cpu" or "cpuN" prefix
    const char *p = line + 3;
    while (*p && *p != ' ')
      ++p;

    CpuCoreStat &stat = result.data[idx];
    ulong user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0,
          softirq = 0;
    sscanf(p, "%lu %lu %lu %lu %lu %lu %lu", &user, &nice, &system, &idle,
           &iowait, &irq, &softirq);
    stat = cpu_core_stat_from_ticks(user, nice, system, idle, iowait, irq,
                                    softirq);
    ++idx;
  }

  fclose(stat_file);
  return result;
}

// Reads /proc/uptime, in clock ticks so it compares directly against
// ProcessStat::starttime.
static uint64_t read_uptime_ticks(const uint64_t ticks_in_second) {
  ZoneScoped;
  FILE *uptime_file = fopen("/proc/uptime", "r");
  if (!uptime_file) {
    return 0;
  }
  double uptime_secs = 0.0;
  const int parsed = fscanf(uptime_file, "%lf", &uptime_secs);
  fclose(uptime_file);
  if (parsed != 1 || uptime_secs < 0.0) {
    return 0;
  }
  return static_cast<uint64_t>(uptime_secs * ticks_in_second);
}

// Reads /proc/diskstats for system-wide disk I/O stats
// Aggregates all block devices (skips partitions by looking at device naming)
static DiskIoStat read_disk_io_stats() {
  ZoneScoped;
  FILE *diskstats_file = fopen("/proc/diskstats", "r");
  if (!diskstats_file) {
    return {};
  }

  DiskIoStat result = {};
  char line[256];
  while (fgets(line, sizeof(line), diskstats_file)) {
    int major, minor;
    char device[64];
    ulonglong reads_completed, reads_merged, sectors_read, ms_reading;
    ulonglong writes_completed, writes_merged, sectors_written, ms_writing;

    int parsed =
        sscanf(line, "%d %d %63s %llu %llu %llu %llu %llu %llu %llu %llu",
               &major, &minor, device, &reads_completed, &reads_merged,
               &sectors_read, &ms_reading, &writes_completed, &writes_merged,
               &sectors_written, &ms_writing);
    if (parsed < 11) {
      continue;
    }

    // Skip partitions (devices ending with a digit after letters like sda1,
    // nvme0n1p1) Include: sda, sdb, nvme0n1, vda, etc. Skip: sda1, sda2,
    // nvme0n1p1, loop0, ram0, etc.
    size_t len = strlen(device);
    if (len == 0) continue;

    // Skip loop and ram devices
    if (strncmp(device, "loop", 4) == 0 || strncmp(device, "ram", 3) == 0) {
      continue;
    }

    // nvme/mmcblk whole disks end in a digit; their partitions add a 'p'
    // separator (nvme0n1p1, mmcblk0p1). Others use the trailing-digit rule.
    bool is_partition = false;
    if (strncmp(device, "nvme", 4) == 0 || strncmp(device, "mmcblk", 6) == 0) {
      const char *p = strrchr(device, 'p');
      if (p && p > device && p[1] >= '0' && p[1] <= '9') {
        is_partition = true;
      }
    } else {
      char last = device[len - 1];
      if (last >= '0' && last <= '9') {
        is_partition = true;
      }
    }

    if (is_partition) {
      continue;
    }

    result.sectors_read += sectors_read;
    result.sectors_written += sectors_written;
  }

  fclose(diskstats_file);
  return result;
}

// Reads /proc/net/dev for system-wide network I/O stats
// Aggregates all network interfaces except loopback
static NetIoStat read_net_io_stats() {
  ZoneScoped;
  FILE *netdev_file = fopen("/proc/net/dev", "r");
  if (!netdev_file) {
    return {};
  }

  NetIoStat result = {};
  char line[512];
  // Skip first two header lines
  if (!fgets(line, sizeof(line), netdev_file) ||
      !fgets(line, sizeof(line), netdev_file)) {
    fclose(netdev_file);
    return {};
  }

  while (fgets(line, sizeof(line), netdev_file)) {
    char interface[64];
    ulonglong rx_bytes, rx_packets, rx_errs, rx_drop, rx_fifo, rx_frame;
    ulonglong rx_compressed, rx_multicast;
    ulonglong tx_bytes, tx_packets, tx_errs, tx_drop, tx_fifo, tx_colls;
    ulonglong tx_carrier, tx_compressed;

    // Format: "iface: rx_bytes rx_packets ... tx_bytes tx_packets ..."
    int parsed = sscanf(
        line,
        " %63[^:]: %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu "
        "%llu %llu %llu %llu",
        interface, &rx_bytes, &rx_packets, &rx_errs, &rx_drop, &rx_fifo,
        &rx_frame, &rx_compressed, &rx_multicast, &tx_bytes, &tx_packets,
        &tx_errs, &tx_drop, &tx_fifo, &tx_colls, &tx_carrier, &tx_compressed);
    if (parsed < 10) {
      continue;
    }

    // Skip loopback interface
    if (strncmp(interface, "lo", 2) == 0 && interface[2] == '\0') {
      continue;
    }

    result.bytes_received += rx_bytes;
    result.bytes_transmitted += tx_bytes;
  }

  fclose(netdev_file);
  return result;
}

// Read the symbolic kernel function a task is blocked in from
// /proc/<pid>/task/<tid>/wchan. A running task reads back as "0"; map that (and
// any error) to "" so callers can treat it as "not blocked".
static const char *read_thread_wchan(const Pid pid, const int tid,
                                     BumpArena &arena) {
  char path[128];
  snprintf(path, sizeof(path), "/proc/%d/task/%d/wchan", pid, tid);
  FILE *file = fopen(path, "r");
  if (!file) {
    return "";
  }
  char buf[64];
  const char *result = "";
  if (fgets(buf, sizeof(buf), file)) {
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
      --len;
    }
    if (len > 0 && !(len == 1 && buf[0] == '0')) {
      result = arena.alloc_string_copy(buf, len);
    }
  }
  fclose(file);
  return result;
}

// Read all threads for a process from /proc/[pid]/task/
static Array<ProcessStat> read_process_threads(const Pid pid,
                                               BumpArena &arena) {
  ZoneScoped;
  char task_path[64];
  snprintf(task_path, sizeof(task_path), "/proc/%d/task", pid);

  DIR *task_dir = opendir(task_path);
  if (!task_dir) {
    return {};
  }

  LinkedList<int> tids = {};
  while (const dirent *entry = readdir(task_dir)) {
    if (entry->d_type != DT_DIR) continue;

    char *end = nullptr;
    long tid = strtol(entry->d_name, &end, 10);
    if (tid <= 0 || *end != '\0') continue;

    *tids.emplace_front(arena) = static_cast<int>(tid);
  }
  closedir(task_dir);

  Array<ProcessStat> result = Array<ProcessStat>::create(arena, tids.size);
  const LinkedNode<int> *it = tids.head;
  ProcessStat *it_result = result.data;

  while (it) {
    const int tid = it->value;

    char stat_path[128];
    char comm_path[128];
    snprintf(stat_path, sizeof(stat_path), "/proc/%d/task/%d/stat", pid, tid);
    snprintf(comm_path, sizeof(comm_path), "/proc/%d/task/%d/comm", pid, tid);

    if (read_thread_stat(tid, stat_path, comm_path, arena, it_result)) {
      it_result->wchan = read_thread_wchan(pid, tid, arena);
      ++it_result;
    }
    it = it->next;
  }
  result.size = it_result - result.data;

  // Sort by TID
  std::sort(
      result.data, result.data + result.size,
      [](const ProcessStat &a, const ProcessStat &b) { return a.pid < b.pid; });

  return result;
}

// Read threads for all watched PIDs using the gathering thread's local array
static Array<ThreadSnapshot>
read_watched_threads(const GrowingArray<Pid> &watched_pids, BumpArena &arena) {
  ZoneScoped;
  if (watched_pids.size() == 0) {
    return {};
  }

  Array<ThreadSnapshot> result =
      Array<ThreadSnapshot>::create(arena, watched_pids.size());
  for (uint32_t i = 0; i < watched_pids.size(); ++i) {
    result.data[i].pid = watched_pids.data()[i];
    result.data[i].threads =
        read_process_threads(watched_pids.data()[i], arena);
  }

  return result;
}

// Reads /proc/meminfo for system-wide memory stats
// Values are in kB (as reported by /proc/meminfo)
static MemInfo read_mem_info() {
  ZoneScoped;
  FILE *meminfo_file = fopen("/proc/meminfo", "r");
  if (!meminfo_file) {
    return {};
  }

  MemInfo result = {};
  char line[256];

  while (fgets(line, sizeof(line), meminfo_file)) {
    char key[64];
    ulong value;
    // Format: "FieldName:       value kB"
    if (sscanf(line, "%63[^:]: %lu kB", key, &value) == 2) {
      if (strcmp(key, "MemTotal") == 0) {
        result.mem_total = value;
      } else if (strcmp(key, "MemAvailable") == 0) {
        result.mem_available = value;
      } else if (strcmp(key, "Cached") == 0) {
        result.cached = value;
      } else if (strcmp(key, "Buffers") == 0) {
        result.buffers = value;
      } else if (strcmp(key, "Shmem") == 0) {
        result.shared = value;
      } else if (strcmp(key, "SReclaimable") == 0) {
        result.sreclaimable = value;
      }
    }
  }

  fclose(meminfo_file);
  return result;
}

void process_stat_gather(GatheringState &state, Sync &sync) {
  const float period_secs = sync.update_period.load();
  {
    std::unique_lock<std::mutex> lock(sync.quit_mutex);
    if (period_secs <= 0.0f) {
      // Paused: wait until quit or period changes
      sync.quit_cv.wait(lock, [&sync] {
        return sync.quit.load() || sync.update_period.load() > 0.0f;
      });
    } else {
      sync.quit_cv.wait_until(
          lock,
          SteadyTimePoint{std::chrono::nanoseconds{
              state.last_update.shifted(DataSeconds{period_secs}).at_ns}});
    }
  }
  if (sync.quit.load()) {
    return;
  }

  // Drain watch/unwatch queues to update local watched PIDs
  Pid pid = 0;
  while (sync.thread_watch_queue.pop(pid)) {
    // Check if already watched
    bool found = false;
    for (const Pid watched_pid : state.watched_pids) {
      if (watched_pid == pid) {
        found = true;
        break;
      }
    }
    if (!found) {
      *state.watched_pids.emplace_back(state.watched_pids_arena) = pid;
    }
  }
  while (sync.thread_unwatch_queue.pop(pid)) {
    for (Pid &watched_pid : state.watched_pids) {
      if (watched_pid == pid) {
        // Swap with last element and shrink
        watched_pid = state.watched_pids.data()[state.watched_pids.size() - 1];
        state.watched_pids.shrink_to(state.watched_pids.size() - 1);
        break;
      }
    }
  }

  ZoneScoped;
  BumpArena arena = BumpArena::create();
  const auto process_stats = read_all_processes(arena, state.usernames);
  const auto cpu_stats = read_cpu_stats(arena);
  const auto mem_info = read_mem_info();
  const auto disk_io_stats = read_disk_io_stats();
  const auto net_io_stats = read_net_io_stats();
  const auto uptime_ticks = read_uptime_ticks(state.ticks_in_second);
  const auto thread_snapshots = read_watched_threads(state.watched_pids, arena);

  state.last_update = SteadyTimeDataPoint::now();
  const SystemTimePoint system_now = SystemClock::now();
  const bool pushed = sync.update_queue.push(UpdateSnapshot{
      arena, process_stats, cpu_stats, mem_info, disk_io_stats, net_io_stats,
      uptime_ticks, thread_snapshots, state.last_update, system_now});
  if (pushed) {
    sock_notify_data_ready(sync);
  } else {
    arena.destroy();
  }
}
