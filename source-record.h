/* Source Record status API shared by the plugin and status window. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct source_record_status {
	char *source_name;
	char *parent_name;
	char *filter_name;
	char *output_path;
	char *last_error;
	char *view_format;
	char *encoder_name;
	char *encoder_codec;
	char *audio_name;
	char *container_format;
	char *scaled_resolution;
	char *wanted_view_format;
	bool filter_enabled;
	bool record_requested;
	bool stream_requested;
	bool replay_requested;
	bool file_output_active;
	bool file_output_starting;
	bool file_output_stopping;
	bool stream_output_active;
	bool stream_output_starting;
	bool stream_output_stopping;
	bool replay_output_active;
	bool replay_output_starting;
	bool replay_output_stopping;
	bool encoder_active;
	bool view_ready;
	bool view_rebuild_pending;
	bool encoder_mismatch;
	uint32_t width;
	uint32_t height;
	uint64_t total_frames;
	uint64_t dropped_frames;
	int start_failures;
	uint64_t next_retry_ns;
	bool split_enabled;
	uint64_t split_current_size_mb;
	uint64_t split_max_size_mb;
	uint64_t split_current_time_sec;
	uint64_t split_max_time_sec;
	char *split_reason;
	uint64_t split_count;
};

size_t source_record_status_count(void);
bool source_record_status_get(size_t index, struct source_record_status *status);
void source_record_status_free(struct source_record_status *status);
bool source_record_status_start(size_t index);
bool source_record_status_stop(size_t index);
bool source_record_status_split(size_t index);

void source_record_status_ui_init(void);
void source_record_status_ui_unload(void);

#ifdef __cplusplus
}
#endif
