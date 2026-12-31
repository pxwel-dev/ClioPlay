/* P1: bounded, session-local learning diagnostics. No coordinates, road keys,
 * timestamps or new persistent model format. Only existing opt-in debug log
 * gets an aggregate summary at finish; counters reset at begin/stop/clear. */
#ifndef CLIO_LEARNING_DIAG_H
#define CLIO_LEARNING_DIAG_H
#define LD_A6_STORE(X) X(a6_loaded) X(a6_save_failed) X(a7_loaded) X(a7_committed) X(a7_save_failed) X(pe_scan_slices) X(pe_scan_ms) X(pe_scan_max_ms) X(pe_wx_queries) X(pe_wx_certified) X(pe_wx_reused) X(pe_wx_ms) X(pe_wx_max_ms) X(wx_route_runs) X(wx_route_ms) X(wx_route_max_ms)
#define LD_A6_FIELDS(X) LD_A6_STORE(X) X(a6_observations) X(a6_recovered) X(a6_supported) X(a6_predicted_ds) X(a6_actual_ds) X(a6_base_ds) X(a6_abs_error_ds) X(a6_static_error_ds) X(a6_committed) X(a6_aborted) X(a6_paused)
#define LD_G8_FIELDS(X) X(g8_pending) X(g8_entry_armed) X(g8_entry_accepted) X(g8_attempts) X(g8_assigned) X(g8_ambiguous) X(g8_paths) X(g8_contextual) X(g8_budget) X(g8_disconnected) X(g8_invalid) X(g8_infeasible) X(g8_reads) X(g8_dropped) X(g8_search_ms) X(g8_search_max_ms)
#define LD_FIELDS(X) \
 X(recorder_samples) X(invalid_fix) X(sample_too_soon) X(predeparture) \
 X(learn_calls) X(not_started) X(graph_missing) X(atlas_probe) X(route_calculating) X(region_mismatch) \
 X(graph_open_attempt) X(graph_open_failed) X(no_candidates) X(no_directional) X(ambiguous) X(arc_length) X(matched) \
 X(track_starts) X(armed_starts) X(entry_no_key) X(entry_no_epoch) X(entry_late) X(entry_slow) \
 X(abandon_graph) X(abandon_region) X(abandon_match) X(abandon_arc) X(abandon_gap) X(abandon_regression) X(abandon_stop) \
 X(gap_shadow_pending) X(gap_shadow_attempt) X(gap_shadow_same_arc) X(gap_shadow_turn) X(gap_shadow_rejected) \
 X(gap_motion_g3) X(gap_motion_g4) \
 X(g2c_retained) X(g2c_pending) X(g2c_bridge) X(g2c_accepted) X(g2c_accepted_gap) X(g2c_excess_unknown) \
 X(exit_coverage) X(exit_elapsed) X(traversal_accepted) X(base_read_failed) \
 X(road_stage) X(road_stage_rejected) X(road_stage_full) X(road_commit) X(road_commit_failed) X(road_evicted) \
 X(class_stage) X(class_stage_rejected) X(class_stage_full) X(class_commit) \
 X(stop_confirmed) X(stop_trimmed) X(stop_cancelled) X(stop_ambiguous) \
 X(stop_prompted) X(stop_temp) X(stop_traffic) X(stop_prompt_timeout) \
 X(session_ineligible) X(raw_flush_failed) X(mob_save_failed) X(ml_save_failed) X(ni_save_failed) X(mob_saved) LD_A6_FIELDS(X) LD_G8_FIELDS(X)
#define LD_ENUM(name) LD_##name,
enum { LD_FIELDS(LD_ENUM) LD_COUNT };
#undef LD_ENUM
static u32 ld_counts[LD_COUNT];
static void ld_reset(void){memzero(ld_counts,sizeof(ld_counts));}
/* Signed display helper is safe for the deliberately signed-positive cap. */
static void ld_add(unsigned field,u32 n){if(field<LD_COUNT){u32 old=ld_counts[field];ld_counts[field]=n>0x7fffffffu-old?0x7fffffffu:old+n;}}
static void ld_inc(unsigned field){ld_add(field,1u);}
/* Optional debug-only wall-clock timings; reject backward/implausibly long
 * samples and saturate at the same positive signed limit as other counts. */
static void ld_timing(unsigned total,unsigned peak,u32 start,u32 end){
 u32 ms=end-start;if(ms>60000u||total>=LD_COUNT||peak>=LD_COUNT)return;
 ld_add(total,ms);if(ms>ld_counts[peak])ld_counts[peak]=ms;
}
#define LD_NAME(name) #name,
static const char*const ld_names[]={LD_FIELDS(LD_NAME)};
#undef LD_NAME
static void ld_emit(void){
 if(!pref.debug)return;
 /* One bounded line per group, only at existing session finish. No logging
  * in matching hot path; never retain these counters after opt-out. */
 debug_log(STATE_LOG,"LEARN DIAG BEGIN v1");
 char line[256];
 for(unsigned i=0;i<LD_COUNT;i+=5u){
  line[0]=0;appendstr(line,sizeof(line),"LEARN DIAG v1");
  for(unsigned j=i;j<LD_COUNT&&j<i+5u;j++){
   appendstr(line,sizeof(line)," ");appendstr(line,sizeof(line),ld_names[j]);
   appendstr(line,sizeof(line),"=");append_int(line,sizeof(line),(int)ld_counts[j]);
  }
  debug_log(STATE_LOG,line);
 }
 debug_log(STATE_LOG,"LEARN DIAG END v1");
}
#undef LD_FIELDS
#undef LD_A6_FIELDS
#undef LD_G8_FIELDS
#endif
