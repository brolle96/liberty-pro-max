// thermal: once a second, prints macOS thermal state, temperature sensors (IOHID, no root),
// and Apple Silicon CPU/GPU actual clock frequencies & utilization (IOReport + pmgr DVFS, no root).
// Columns:
//   time state max_cpu_c max_gpu_c max_any_c p_mhz p_act e_mhz e_act gpu_mhz gpu_act gpu_w
// Usage: thermal [seconds]   (0 or none: until killed)
// Build: clang -O2 -fobjc-arc -framework Foundation -framework IOKit thermal.m -o thermal
#import <Foundation/Foundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hidsystem/IOHIDEventSystemClient.h>
#include <dlfcn.h>
#include <string.h>

typedef struct __IOHIDEvent* IOHIDEventRef;
typedef struct __IOHIDServiceClient* IOHIDServiceClientRef;
extern IOHIDEventSystemClientRef IOHIDEventSystemClientCreate(CFAllocatorRef);
extern int IOHIDEventSystemClientSetMatching(IOHIDEventSystemClientRef, CFDictionaryRef);
extern IOHIDEventRef IOHIDServiceClientCopyEvent(IOHIDServiceClientRef, int64_t, int32_t, int64_t);
extern CFStringRef IOHIDServiceClientCopyProperty(IOHIDServiceClientRef, CFStringRef);
extern double IOHIDEventGetFloatValue(IOHIDEventRef, int32_t);

#define kHIDPage_AppleVendor 0xff00
#define kHIDUsage_AppleVendor_TemperatureSensor 0x0005
#define kIOHIDEventTypeTemperature 15
#define IOHIDEventFieldBase(type) ((type) << 16)

// IOReport private framework C API (loaded dynamically from /usr/lib/libIOReport.dylib).
typedef struct __IOReportSubscriptionRef* IOReportSubscriptionRef;
typedef CFDictionaryRef (*IORCopyChannelsInGroup_t)(CFStringRef, CFStringRef, uint64_t, uint64_t, uint64_t);
typedef void (*IORMergeChannels_t)(CFDictionaryRef, CFDictionaryRef, CFTypeRef);
typedef IOReportSubscriptionRef (*IORCreateSubscription_t)(void*, CFMutableDictionaryRef, CFMutableDictionaryRef*, uint64_t, CFTypeRef);
typedef CFDictionaryRef (*IORCreateSamples_t)(IOReportSubscriptionRef, CFMutableDictionaryRef, CFTypeRef);
typedef CFDictionaryRef (*IORCreateSamplesDelta_t)(CFDictionaryRef, CFDictionaryRef, CFTypeRef);
typedef CFStringRef (*IORChannelGetGroup_t)(CFDictionaryRef);
typedef CFStringRef (*IORChannelGetSubGroup_t)(CFDictionaryRef);
typedef CFStringRef (*IORChannelGetChannelName_t)(CFDictionaryRef);
typedef int32_t (*IORStateGetCount_t)(CFDictionaryRef);
typedef CFStringRef (*IORStateGetNameForIndex_t)(CFDictionaryRef, int32_t);
typedef int64_t (*IORStateGetResidency_t)(CFDictionaryRef, int32_t);
typedef int64_t (*IORSimpleGetIntegerValue_t)(CFDictionaryRef, int32_t);
typedef CFStringRef (*IORChannelGetUnitLabel_t)(CFDictionaryRef);

typedef struct {
  double mhz[64];
  int count;
} FreqTable;

static FreqTable load_dvfs_table(io_service_t pmgr, CFStringRef prop) {
  FreqTable tbl;
  memset(&tbl, 0, sizeof(tbl));
  if (!pmgr) return tbl;
  CFTypeRef ref = IORegistryEntryCreateCFProperty(pmgr, prop, kCFAllocatorDefault, 0);
  if (!ref || CFGetTypeID(ref) != CFDataGetTypeID()) {
    if (ref) CFRelease(ref);
    return tbl;
  }
  CFDataRef data = (CFDataRef)ref;
  const uint8_t* bytes = CFDataGetBytePtr(data);
  CFIndex len = CFDataGetLength(data);
  uint32_t raw[64];
  int n = 0;
  uint32_t max_val = 0;
  for (CFIndex off = 0; off + 8 <= len && n < 64; off += 8) {
    uint32_t f = 0;
    memcpy(&f, bytes + off, sizeof(f));
    if (f == 0) continue;  // skip OFF state (e.g. GPU state 0)
    raw[n++] = f;
    if (f > max_val) max_val = f;
  }
  // M1/M2/M3 store Hz (~1e9), while M4 stores CPU tables in kHz (~4.5e6) and GPU in Hz (~1.47e9).
  double scale = (max_val > 100000000u) ? 1e-6 : 1e-3;
  for (int i = 0; i < n; i++) tbl.mhz[i] = (double)raw[i] * scale;
  tbl.count = n;
  CFRelease(ref);
  return tbl;
}

static bool is_idle_state(NSString* sn) {
  if (!sn) return true;
  return [sn isEqualToString:@"IDLE"] || [sn isEqualToString:@"OFF"] || [sn isEqualToString:@"DOWN"];
}

int main(int argc, char** argv) {
  @autoreleasepool {
    int secs = argc > 1 ? atoi(argv[1]) : 0;

    // 1. IOHID temperature sensors
    IOHIDEventSystemClientRef sys = IOHIDEventSystemClientCreate(kCFAllocatorDefault);
    NSDictionary* match = @{@"PrimaryUsagePage" : @(kHIDPage_AppleVendor),
                            @"PrimaryUsage" : @(kHIDUsage_AppleVendor_TemperatureSensor)};
    IOHIDEventSystemClientSetMatching(sys, (__bridge CFDictionaryRef)match);

    // 2. Load Apple Silicon DVFS tables from pmgr
    io_service_t pmgr = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceNameMatching("pmgr"));
    FreqTable e_tbl = load_dvfs_table(pmgr, CFSTR("voltage-states1-sram"));
    FreqTable p_tbl = load_dvfs_table(pmgr, CFSTR("voltage-states5-sram"));
    FreqTable g_tbl = load_dvfs_table(pmgr, CFSTR("voltage-states9-sram"));
    if (pmgr) IOObjectRelease(pmgr);

    // 3. Initialize IOReport subscription for CPU/GPU performance states & energy
    void* ior = dlopen("/usr/lib/libIOReport.dylib", RTLD_LAZY);
    IORCopyChannelsInGroup_t CopyChannelsInGroup = NULL;
    IORMergeChannels_t MergeChannels = NULL;
    IORCreateSubscription_t CreateSubscription = NULL;
    IORCreateSamples_t CreateSamples = NULL;
    IORCreateSamplesDelta_t CreateSamplesDelta = NULL;
    IORChannelGetGroup_t ChannelGetGroup = NULL;
    IORChannelGetSubGroup_t ChannelGetSubGroup = NULL;
    IORChannelGetChannelName_t ChannelGetChannelName = NULL;
    IORStateGetCount_t StateGetCount = NULL;
    IORStateGetNameForIndex_t StateGetNameForIndex = NULL;
    IORStateGetResidency_t StateGetResidency = NULL;
    IORSimpleGetIntegerValue_t SimpleGetIntegerValue = NULL;
    IORChannelGetUnitLabel_t ChannelGetUnitLabel = NULL;

    IOReportSubscriptionRef sub = NULL;
    CFMutableDictionaryRef subChans = NULL;
    CFDictionaryRef prevSample = NULL;
    double prevTime = [NSDate date].timeIntervalSince1970;

    if (ior) {
      CopyChannelsInGroup = (IORCopyChannelsInGroup_t)dlsym(ior, "IOReportCopyChannelsInGroup");
      MergeChannels = (IORMergeChannels_t)dlsym(ior, "IOReportMergeChannels");
      CreateSubscription = (IORCreateSubscription_t)dlsym(ior, "IOReportCreateSubscription");
      CreateSamples = (IORCreateSamples_t)dlsym(ior, "IOReportCreateSamples");
      CreateSamplesDelta = (IORCreateSamplesDelta_t)dlsym(ior, "IOReportCreateSamplesDelta");
      ChannelGetGroup = (IORChannelGetGroup_t)dlsym(ior, "IOReportChannelGetGroup");
      ChannelGetSubGroup = (IORChannelGetSubGroup_t)dlsym(ior, "IOReportChannelGetSubGroup");
      ChannelGetChannelName = (IORChannelGetChannelName_t)dlsym(ior, "IOReportChannelGetChannelName");
      StateGetCount = (IORStateGetCount_t)dlsym(ior, "IOReportStateGetCount");
      StateGetNameForIndex = (IORStateGetNameForIndex_t)dlsym(ior, "IOReportStateGetNameForIndex");
      StateGetResidency = (IORStateGetResidency_t)dlsym(ior, "IOReportStateGetResidency");
      SimpleGetIntegerValue = (IORSimpleGetIntegerValue_t)dlsym(ior, "IOReportSimpleGetIntegerValue");
      ChannelGetUnitLabel = (IORChannelGetUnitLabel_t)dlsym(ior, "IOReportChannelGetUnitLabel");

      if (CopyChannelsInGroup && MergeChannels && CreateSubscription && CreateSamples && CreateSamplesDelta) {
        CFDictionaryRef c1 = CopyChannelsInGroup(CFSTR("CPU Stats"), NULL, 0, 0, 0);
        CFDictionaryRef c2 = CopyChannelsInGroup(CFSTR("GPU Stats"), NULL, 0, 0, 0);
        CFDictionaryRef c3 = CopyChannelsInGroup(CFSTR("Energy Model"), NULL, 0, 0, 0);
        if (c1) {
          CFMutableDictionaryRef chans = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, c1);
          if (c2) MergeChannels(chans, c2, NULL);
          if (c3) MergeChannels(chans, c3, NULL);
          sub = CreateSubscription(NULL, chans, &subChans, 0, NULL);
          CFRelease(chans);
        }
        if (c1) CFRelease(c1);
        if (c2) CFRelease(c2);
        if (c3) CFRelease(c3);
        if (sub && subChans) {
          prevSample = CreateSamples(sub, subChans, NULL);
          prevTime = [NSDate date].timeIntervalSince1970;
        }
      }
    }

    const char* states[] = {"nominal", "fair", "serious", "critical"};
    setvbuf(stdout, NULL, _IOLBF, 0);

    for (int i = 0; secs == 0 || i < secs; i++) {
      sleep(1);
      double now = [NSDate date].timeIntervalSince1970;
      double dt = now - prevTime;
      if (dt < 0.05) dt = 1.0;

      // Read temperature sensors
      NSArray* services = CFBridgingRelease(IOHIDEventSystemClientCopyServices(sys));
      double cpu = 0, gpu = 0, any = 0;
      for (id s in services) {
        IOHIDServiceClientRef sc = (__bridge IOHIDServiceClientRef)s;
        NSString* name = CFBridgingRelease(IOHIDServiceClientCopyProperty(sc, CFSTR("Product")));
        IOHIDEventRef ev = IOHIDServiceClientCopyEvent(sc, kIOHIDEventTypeTemperature, 0, 0);
        if (!ev) continue;
        double t = IOHIDEventGetFloatValue(ev, IOHIDEventFieldBase(kIOHIDEventTypeTemperature));
        CFRelease(ev);
        if (t <= 0 || t > 150) continue;
        if (t > any) any = t;
        if ([name containsString:@"GPU"]) { if (t > gpu) gpu = t; }
        else if ([name containsString:@"tdie"]) { if (t > cpu) cpu = t; }
      }

      // Read IOReport delta over this 1-second window
      double p_mhz = 0, p_act = 0, e_mhz = 0, e_act = 0, gpu_mhz = 0, gpu_act = 0, gpu_w = 0;
      if (sub && subChans && prevSample) {
        CFDictionaryRef curSample = CreateSamples(sub, subChans, NULL);
        if (curSample) {
          CFDictionaryRef delta = CreateSamplesDelta(prevSample, curSample, NULL);
          if (delta) {
            int64_t p_core_act = 0, p_core_tot = 0;
            int64_t e_core_act = 0, e_core_tot = 0;
            NSArray* arr = [(__bridge NSDictionary*)delta objectForKey:@"IOReportChannels"];
            for (NSDictionary* ch in arr) {
              CFDictionaryRef c = (__bridge CFDictionaryRef)ch;
              NSString* grp = (__bridge NSString*)ChannelGetGroup(c);
              NSString* subg = (__bridge NSString*)ChannelGetSubGroup(c);
              NSString* name = (__bridge NSString*)ChannelGetChannelName(c);
              if (!grp || !name) continue;

              if ([grp isEqualToString:@"CPU Stats"] && [subg isEqualToString:@"CPU Complex Performance States"]) {
                if ([name isEqualToString:@"PCPU"] || [name isEqualToString:@"ECPU"]) {
                  const FreqTable* tbl = [name isEqualToString:@"PCPU"] ? &p_tbl : &e_tbl;
                  int n = StateGetCount(c);
                  int active_idx = 0;
                  double weighted = 0, active_res = 0;
                  for (int k = 0; k < n; k++) {
                    NSString* sn = (__bridge NSString*)StateGetNameForIndex(c, k);
                    int64_t r = StateGetResidency(c, k);
                    if (is_idle_state(sn)) continue;
                    if (active_idx < tbl->count) {
                      weighted += (double)r * tbl->mhz[active_idx];
                      active_res += (double)r;
                    }
                    active_idx++;
                  }
                  double avg = active_res > 0 ? weighted / active_res : 0.0;
                  if ([name isEqualToString:@"PCPU"]) p_mhz = avg;
                  else e_mhz = avg;
                }
              } else if ([grp isEqualToString:@"CPU Stats"] && [subg isEqualToString:@"CPU Core Performance States"]) {
                BOOL is_p = [name hasPrefix:@"PCPU"] && name.length > 4;
                BOOL is_e = [name hasPrefix:@"ECPU"] && name.length > 4;
                if (is_p || is_e) {
                  int n = StateGetCount(c);
                  int64_t tot = 0, act = 0;
                  for (int k = 0; k < n; k++) {
                    NSString* sn = (__bridge NSString*)StateGetNameForIndex(c, k);
                    int64_t r = StateGetResidency(c, k);
                    tot += r;
                    if (!is_idle_state(sn)) act += r;
                  }
                  if (is_p) { p_core_act += act; p_core_tot += tot; }
                  else { e_core_act += act; e_core_tot += tot; }
                }
              } else if ([grp isEqualToString:@"GPU Stats"] && [subg isEqualToString:@"GPU Performance States"] &&
                         [name isEqualToString:@"GPUPH"]) {
                int n = StateGetCount(c);
                int active_idx = 0;
                double weighted = 0, active_res = 0, tot_res = 0;
                for (int k = 0; k < n; k++) {
                  NSString* sn = (__bridge NSString*)StateGetNameForIndex(c, k);
                  int64_t r = StateGetResidency(c, k);
                  tot_res += (double)r;
                  if (is_idle_state(sn)) continue;
                  if (active_idx < g_tbl.count) {
                    weighted += (double)r * g_tbl.mhz[active_idx];
                    active_res += (double)r;
                  }
                  active_idx++;
                }
                gpu_mhz = active_res > 0 ? weighted / active_res : 0.0;
                gpu_act = tot_res > 0 ? 100.0 * active_res / tot_res : 0.0;
              } else if ([grp isEqualToString:@"Energy Model"] && [name isEqualToString:@"GPU Energy"]) {
                int64_t val = SimpleGetIntegerValue(c, 0);
                NSString* unit = (__bridge NSString*)ChannelGetUnitLabel(c);
                double scale = 1e-9;
                if ([unit isEqualToString:@"uJ"]) scale = 1e-6;
                else if ([unit isEqualToString:@"mJ"]) scale = 1e-3;
                gpu_w = ((double)val * scale) / dt;
              }
            }
            if (p_core_tot > 0) p_act = 100.0 * (double)p_core_act / (double)p_core_tot;
            if (e_core_tot > 0) e_act = 100.0 * (double)e_core_act / (double)e_core_tot;
            CFRelease(delta);
          }
          CFRelease(prevSample);
          prevSample = curSample;
          prevTime = now;
        }
      }

      int st = (int)NSProcessInfo.processInfo.thermalState;
      printf("%.0f %s %.1f %.1f %.1f %.0f %.1f %.0f %.1f %.0f %.1f %.2f\n",
             now, states[st & 3], cpu, gpu, any, p_mhz, p_act, e_mhz, e_act, gpu_mhz, gpu_act, gpu_w);
    }

    if (prevSample) CFRelease(prevSample);
  }
  return 0;
}
