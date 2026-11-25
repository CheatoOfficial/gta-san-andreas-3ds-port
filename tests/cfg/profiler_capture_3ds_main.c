#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef PROF_SOURCE
#define PROF_SOURCE "../../hle/core/hle_prof.c"
#endif
#include PROF_SOURCE
static uint64_t tick,step=353;
uint64_t svcGetSystemTick(void) { uint64_t r=tick; tick+=step; return r; }
HleThread *hle_cur;
uint64_t hle_vtime=0x123456789abcdef0ULL;
const int hle_pz_nguest=2;
const char *const hle_pz_gname[]={"synthetic_tree","synthetic_sample"};
const uint32_t hle_pz_gaddr[]={0x12345678,0x10203040};
const unsigned char hle_pz_gov[]={3,0};
const unsigned char hle_pz_gflags[]={0,PZF_SAMPLE};
void hle_logf(const char *fmt,...) {(void)fmt;}
void hle_plat_log_write(const char *s,size_t n) {(void)s;(void)n;}
double hle_host_seconds(void) {return 0;}
int hle_plat_hw_totals(uint64_t v[20],uint64_t *u) {(void)v;(void)u;return 0;}
int hle_plat_hw_door(uint32_t v[20]) {(void)v;return 0;}
void *hle_plat_prof_alloc(size_t n) {return calloc(1,n);}
int hle_plat_write_file(const char *name,const void *data,size_t n) {
 const char *out=getenv("HLE_PROF_TEST_OUT"); assert(out && *out); assert(strcmp(name,"prof.bin")==0); FILE *f=fopen(out,"wb"); assert(f); assert(fwrite(data,1,n,f)==n); assert(!fclose(f)); return 0;
}
int main(void) {
 assert(getenv("HLE_PROF_TEST_OUT") && *getenv("HLE_PROF_TEST_OUT"));
 hle_pz_init(); assert(!hle_pz_on); hle_pz_switch(2); assert(pz_slot==2);
 hle_pz_opt_on=1; hle_pz_opt_capture=2; hle_pz_opt_summary_s=0; hle_pz_init();
 assert(hle_pz_on); assert(pz_timer_ns==1316); assert(pz_pair_ns==2634);
 step=0; tick+=1000; hle_pz_iteration(); uint64_t start=tick;
 hle_pz_switch(1); tick=start+10; hle_pz_enter(0);
 tick=start+110; hle_pz_switch(2); tick=start+210; hle_pz_switch(1);
 tick=start+310; hle_pz_leave(0); assert(pz_zself(0)==200); assert(pz_zincl[0]==200);
 tick=start+320; hle_pz_scope s=hle_pz_scope_begin(1); assert(s.on==2);
 tick=start+720; hle_pz_scope_end(&s); assert(pz_samp[1].calls==1 && pz_samp[1].ticks==400);
 assert(pz_samp_est(1,1,400)==48); assert(pz_samp_est(1,1,100)==0); assert(pz_samp_est(7,0,400)==0);
 tick=start+1200; hle_pz_iteration(); tick=start+1300; hle_pz_report_final();
 assert(hle_vtime==0x123456789abcdef0ULL); puts("PASS init, calibrated ns, switch attribution, sample correction, capture flow, virtual-time sentinel"); return 0;
}
