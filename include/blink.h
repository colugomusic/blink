#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define BLINK_VECTOR_SIZE 64
#define BLINK_OK 0
#define BLINK_TRUE 1
#define BLINK_FALSE 0
#define BLINK_STRING_MAX 128

typedef int      blink_Error;
typedef double   blink_Position;
typedef uint32_t blink_Scale;
typedef float (*blink_ApplyOffsetFn)(float, float);

typedef struct {      int8_t value; } blink_Bool;
typedef struct {      size_t value; } blink_EnvIdx;
typedef struct {      size_t value; } blink_InstanceIdx;
typedef struct {     int64_t value; } blink_ParamIdx;
typedef struct {      size_t value; } blink_PluginIdx;
typedef struct {      size_t value; } blink_SliderIntIdx;
typedef struct {      size_t value; } blink_SliderRealIdx;
typedef struct {      size_t value; } blink_UnitIdx;
typedef struct {     int32_t value; } blink_Flags;
typedef struct {     int64_t value; } blink_ID;
typedef struct {     uint8_t value; } blink_BitDepth;
typedef struct {     uint8_t value; } blink_ChannelCount;
typedef struct {    uint32_t value; } blink_ParamCount;
typedef struct {    uint32_t value; } blink_SR;
typedef struct {    uint64_t value; } blink_FrameCount;
typedef struct {    uint64_t value; } blink_VectorID;
typedef struct { const char* value; } blink_StaticString;
typedef struct { const char* value; } blink_TempString;
typedef struct { const char* value; } blink_UUID;
typedef struct { const blink_ParamIdx* data; size_t size; } blink_ParamIdxArray;

typedef enum {
	blink_AnalysisResult_OK = 0,
	blink_AnalysisResult_Abort = 1,
	blink_AnalysisResult_Error = 2,
} blink_AnalysisResult;

typedef enum {
	blink_ChannelMode_Left = 0,
	blink_ChannelMode_Right = 1,
	blink_ChannelMode_Stereo = 2,
	blink_ChannelMode_StereoSwap = 3,
} blink_ChannelMode;

typedef enum {
	blink_StdIcon_None = 0,
	blink_StdIcon_Amp = 1,
	blink_StdIcon_Pan = 2,
	blink_StdIcon_Pitch = 3,
	blink_StdIcon_SampleOffset = 4,
	blink_StdIcon_Speed = 5,
	blink_StdIcon_Loop = 6,
	blink_StdIcon_Reverse = 7,
	blink_StdIcon_PianoRoll = 8,
} blink_StdIcon;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Standard error codes
// Plugins can define their own error codes which must be > 0
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
enum blink_StdError {
	blink_StdError_None = BLINK_OK,
	blink_StdError_AlreadyInitialized = -1,
	blink_StdError_NotInitialized = -2,
	blink_StdError_NotImplemented = -3,
	blink_StdError_InvalidInstance = -4,
};

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Range types
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef struct {
	float min;
	float max;
} blink_Range;

typedef struct {
	int min;
	int max;
} blink_IntRange;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Modulation point types
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef struct {
	blink_Position x;
	float y;
} blink_RealPoint;

typedef struct {
	blink_Position x;
	int64_t y;
} blink_IntPoint;

typedef struct {
	blink_Position x;
	blink_Scale y;
} blink_ChordBlock;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Modulation point array types
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef struct {
	size_t count;
	blink_RealPoint* data;
	float min;
	float max;
} blink_RealPoints;

typedef struct {
	size_t count;
	blink_IntPoint* data;
	int64_t min;
	int64_t max;
} blink_IntPoints;

typedef struct {
	size_t count;
	blink_ChordBlock* data;
} blink_ChordBlocks;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Param data
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef struct {
	blink_ChordBlocks points;
} blink_UniformChordData;

typedef struct {
	blink_RealPoints points;
	float default_value;
} blink_UniformEnvData;

typedef struct {
	blink_IntPoints points;
	int64_t default_value;
} blink_UniformOptionData;

typedef struct {
	blink_RealPoints points;
	float default_value;
} blink_UniformSliderRealData;

typedef struct {
	blink_IntPoints points;
	int64_t default_value;
} blink_UniformSliderIntData;

typedef union {
	blink_UniformChordData chord;
	blink_UniformEnvData env;
	blink_UniformOptionData option;
	blink_UniformSliderIntData slider_int;
	blink_UniformSliderRealData slider_real;
} blink_UniformParamData;

// The uniform param data describes the entire block. Varying param data arrives while
// the block is being played (e.g. because of something the user is doing with a MIDI
// controller), so there is no way of knowing in advance what it's going to be.
typedef enum {
	// Combine the value with the uniform value, in the same way as the parameter's
	// blink_ApplyOffsetFn. That's a sum by default, but it's a multiplication for
	// some parameters (e.g. BLINK_STD_UUID_AMP.)
	blink_VaryingValueMode_Offset   = 1 << 0,
	// Use the value instead of the uniform value.
	blink_VaryingValueMode_Override = 1 << 1,
} blink_VaryingValueMode;

typedef struct {
	blink_ParamIdx param_idx;
	blink_VaryingValueMode mode;
	// This is what the value should be at the end of the vector. Plugins should
	// smooth out the change from the previous value.
	float value;
} blink_VaryingValue;

// The host only sends values for parameters which have blink_ParamFlags_Varying, and
// at most one value for each of them per vector.
//
// A value stays in effect until the unit receives another one for the same parameter,
// or is reset. The first one after a reset should be applied immediately, without any
// smoothing. If a unit hasn't received one since it was reset then only the uniform
// data applies.
typedef struct {
	size_t count;
	// May be NULL if count is zero.
	const blink_VaryingValue* values;
} blink_VaryingParamData;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Param Flags
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef enum {
	blink_ParamFlags_None                       = 1 << 0,
	blink_ParamFlags_AlwaysShowWhenGroupVisible = 1 << 1,  // Will not appear in modulator tree
	blink_ParamFlags_CanManipulate              = 1 << 2,  // Has no effect for int sliders
	blink_ParamFlags_DefaultActive              = 1 << 3,
	blink_ParamFlags_DefaultAlwaysVisible       = 1 << 4,
	blink_ParamFlags_DefaultDisabled            = 1 << 5,
	blink_ParamFlags_Hidden                     = 1 << 6,
	blink_ParamFlags_HostClamp                  = 1 << 7,  // Host will clamp values to clamp_range, after applying manipulator offsets
	blink_ParamFlags_IconOnly                   = 1 << 8,  // Only show icon in button
	blink_ParamFlags_IsToggle                   = 1 << 9,  // Option will be treated as an ON/OFF toggle
	blink_ParamFlags_MovesDisplay               = 1 << 10, // Editing should trigger a visual update
	blink_ParamFlags_ShowButton                 = 1 << 11,
	blink_ParamFlags_ShowInContextMenu          = 1 << 12,
	blink_ParamFlags_Varying                    = 1 << 13, // The plugin responds to blink_VaryingParamData for this parameter
	blink_ParamFlags_FrequencyResponseBandParam = 1 << 14, // Should only be shown when the associated band is selected.
	blink_ParamFlags_UpdateParamSettings        = 1 << 15, // The host should call blink_get_param_settings and respond accordingly whenever this parameter's value changes.
} blink_ParamFlags;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Envelope Flags
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef enum {
	blink_EnvFlags_None         = 1 << 0,
	blink_EnvFlags_NoGridLabels = 1 << 1,
} blink_EnvFlags;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Plugin Flags
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef enum {
	blink_PluginFlags_None                 = 1 << 0,
	blink_PluginFlags_DefaultNoteTriggered = 1 << 1, // Only for effects. When the host can play the effect with notes, it should only process audio while a note is playing, unless the user chooses otherwise. Without this it processes audio all the time by default.
	blink_PluginFlags_EnableWarpMarkers    = 1 << 2, // Blockhead should enable warp markers. From the plugin's perspective this just means warp data will be passed in to process(). It is up to the plugin to interpret this data.
	blink_PluginFlags_HasIcon              = 1 << 3, // The host will try to find an icon resource at res/icon.png. If there isn't one, a default icon will be used.
	blink_PluginFlags_Spectral             = 1 << 4, // Blockhead should show the spectral analysis of the baked block by default instead of the audio waveform.
} blink_PluginFlags;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Resource Data
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef struct {
	size_t size;
	const char* data;
} blink_ResourceData;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Plugin Info
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
typedef struct {
	// Unique identifier for this plugin
	blink_UUID uuid; 
	// The name of the plugin
	blink_StaticString name; 
	// The name of the company or person who made the plugin
	// May be null if there isn't one
	blink_StaticString vendor;
	// The plugin category as a list of strings delimited by '|'
	// e.g. 
	//	"Destruction"
	//	"Filters|Butterworth"
	//	"Space|Reverbs"
	// May be null for no category
	blink_StaticString category; 
	// The plugin version string
	// Usual format is something like v0.0.0
	blink_StaticString version; 
	// blink_PluginFlags
	blink_Flags flags;
} blink_PluginInfo;

typedef blink_Bool (*blink_GetGridLine)(int index, float* out);
typedef float      (*blink_GetStepLine)(int index, float step_size);
typedef float      (*blink_SnapValue)(float value, float step_size, float snap_amount);
typedef float      (*blink_Tweak_ConstrainReal)(float value);
typedef float      (*blink_Tweak_DecrementReal)(float value, bool precise);
typedef float      (*blink_Tweak_DragReal)(float value, int pixels, bool precise);
typedef blink_Bool (*blink_Tweak_FromStringReal)(const char* string, float* out);
typedef float      (*blink_Tweak_IncrementReal)(float value, bool precise);
typedef float      (*blink_Tweak_StepifyReal)(float value);
typedef int64_t    (*blink_Tweak_ConstrainInt)(int64_t value);
typedef int64_t    (*blink_Tweak_DecrementInt)(int64_t value, bool precise);
typedef int64_t    (*blink_Tweak_DragInt)(int64_t value, int pixels, bool precise);
typedef blink_Bool (*blink_Tweak_FromStringInt)(const char* string, int64_t* out);
typedef int64_t    (*blink_Tweak_IncrementInt)(int64_t value, bool precise);
typedef int64_t    (*blink_Tweak_StepifyInt)(int64_t value);
typedef void       (*blink_Tweak_ToStringInt)(int64_t value, char buffer[BLINK_STRING_MAX]);
typedef void       (*blink_Tweak_ToStringReal)(float value, char buffer[BLINK_STRING_MAX]);

typedef struct {
	blink_Tweak_ToStringReal to_string;
	blink_Tweak_FromStringReal from_string;
	blink_Tweak_ConstrainReal constrain;
	blink_Tweak_DragReal drag;
	blink_Tweak_IncrementReal increment;
	blink_Tweak_DecrementReal decrement;
	blink_Tweak_StepifyReal stepify;
} blink_TweakerReal;

typedef struct {
	blink_Tweak_ToStringInt to_string;
	blink_Tweak_FromStringInt from_string;
	blink_Tweak_ConstrainInt constrain;
	blink_Tweak_DragInt drag;
	blink_Tweak_IncrementInt increment;
	blink_Tweak_DecrementInt decrement;
	blink_Tweak_StepifyInt stepify;
} blink_TweakerInt;

typedef struct {
	blink_GetGridLine get_grid_line;
	blink_GetStepLine get_step_line;
	blink_SnapValue snap_value;
	blink_Tweak_StepifyReal stepify;
	blink_Tweak_ToStringReal to_string;
} blink_EnvFns;

typedef struct {
	// True if the plugin needs to analyze samples in some way.
	// Analysis happens once per sample.
	blink_Bool requires_sample_analysis; 
	// True if the waveform resulting from the sample transformation
	// could be substantially different from the waveform generated
	// by blink_sampler_draw(). If this is true then Blockhead will
	// draw a second waveform for the baked block data.
	blink_Bool baked_waveform_could_be_different;
} blink_SamplerInfo;

typedef struct {
	// How many bands are there?
	size_t band_count;
	// Array of {band_count} option parameters to use for enabling/disabling bands.
	const blink_ParamIdx* enabled;
	// Array of {band_count} slider-real parameters to adjust when the user left-clicks and drags a point horizontally (this is assumed to be the band frequency stored as a value from 0 to 1.)
	const blink_ParamIdx* frequency;
	// Optional array of {band_count} slider-real parameters to adjust when the user left-clicks and drags a point vertically (probably the gain sliders.)
	const blink_ParamIdx* mb_left_vertical;
	// Optional array of {band_count} slider-real parameters to adjust when the user left-clicks and drags a point horizontally while the Ctrl key is held down (or the Command key on macOS.)
	const blink_ParamIdx* mb_left_horizontal_ctrl;
	// Optional array of {band_count} slider-real parameters to adjust when the user left-clicks and drags a point vertically while the Ctrl key is held down (or the Command key on macOS.)
	const blink_ParamIdx* mb_left_vertical_ctrl;
	// Optional array of {band_count} parameter lists for the extra per-band parameters. Blockhead will generate extra controls to be shown when the band is selected.
	const blink_ParamIdxArray* extra;
} blink_FrequencyResponseInfo;

typedef struct { const blink_FrequencyResponseInfo* data; size_t size; } blink_FrequencyResponseInfoArray;

typedef blink_EnvIdx               (*blink_host_add_env)(void*);
typedef blink_ParamIdx             (*blink_host_add_param_chord)(void*, blink_PluginIdx plugin_idx, blink_UUID uuid);
typedef blink_ParamIdx             (*blink_host_add_param_env)(void*, blink_PluginIdx plugin_idx, blink_UUID uuid);
typedef blink_ParamIdx             (*blink_host_add_param_option)(void*, blink_PluginIdx plugin_idx, blink_UUID uuid);
typedef blink_ParamIdx             (*blink_host_add_param_slider_int)(void*, blink_PluginIdx plugin_idx, blink_UUID uuid);
typedef blink_ParamIdx             (*blink_host_add_param_slider_real)(void*, blink_PluginIdx plugin_idx, blink_UUID uuid);
typedef blink_SliderIntIdx         (*blink_host_add_slider_int)(void*);
typedef blink_SliderRealIdx        (*blink_host_add_slider_real)(void*);
typedef float                      (*blink_host_read_param_env_default_value)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx);
typedef blink_EnvIdx               (*blink_host_read_param_env_env)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx);
typedef int64_t                    (*blink_host_read_param_option_default_value)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx);
typedef float                      (*blink_host_read_param_slider_real_default_value)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx);
typedef int64_t                    (*blink_host_read_param_slider_int_default_value)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx);
typedef blink_SliderRealIdx        (*blink_host_read_param_slider_real_slider)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx);
typedef void                       (*blink_host_write_env_add_flags)(void*, blink_EnvIdx env_idx, int value);
typedef void                       (*blink_host_write_env_default_max)(void*, blink_EnvIdx env_idx, float value);
typedef void                       (*blink_host_write_env_default_min)(void*, blink_EnvIdx env_idx, float value);
typedef void                       (*blink_host_write_env_default_snap_amount)(void*, blink_EnvIdx env_idx, float value);
typedef void                       (*blink_host_write_env_default_value)(void*, blink_EnvIdx env_idx, float value);
typedef void                       (*blink_host_write_env_fns)(void*, blink_EnvIdx env_idx, blink_EnvFns fns);
typedef void                       (*blink_host_write_env_max_slider)(void*, blink_EnvIdx env_idx, blink_SliderRealIdx sld_idx);
typedef void                       (*blink_host_write_env_min_slider)(void*, blink_EnvIdx env_idx, blink_SliderRealIdx sld_idx);
typedef void                       (*blink_host_write_env_step_size_slider)(void*, blink_EnvIdx env_idx, blink_SliderRealIdx sld_idx);
typedef void                       (*blink_host_write_env_value_slider)(void*, blink_EnvIdx env_idx, blink_SliderRealIdx sld_idx);
typedef void                       (*blink_host_write_param_add_flags)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, int flags);
typedef void                       (*blink_host_write_param_add_subparam)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_ParamIdx subparam_idx);
typedef void                       (*blink_host_write_param_env_apply_offset_fn)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_ApplyOffsetFn fn);
typedef void                       (*blink_host_write_param_env_clamp_range)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_Range range);
typedef void                       (*blink_host_write_param_env_env)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_EnvIdx env_idx);
typedef void                       (*blink_host_write_param_env_offset_env)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_EnvIdx env_idx);
typedef void                       (*blink_host_write_param_env_override_env)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_EnvIdx env_idx);
typedef void                       (*blink_host_write_param_group)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_StaticString group_name);
typedef void                       (*blink_host_write_param_icon)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_StdIcon icon);
typedef void                       (*blink_host_write_param_long_desc)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_StaticString value);
typedef void                       (*blink_host_write_param_manip_delegate)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_ParamIdx delegate_idx);
typedef void                       (*blink_host_write_param_name)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_StaticString value);
typedef void                       (*blink_host_write_param_option_add_string)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_TempString value);
typedef void                       (*blink_host_write_param_option_default_value)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, int64_t value);
typedef void                       (*blink_host_write_param_short_name)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_StaticString value);
typedef void                       (*blink_host_write_param_slider_real_apply_offset_fn)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_ApplyOffsetFn fn);
typedef void                       (*blink_host_write_param_slider_real_offset_env)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_EnvIdx env_idx);
typedef void                       (*blink_host_write_param_slider_real_override_env)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_EnvIdx env_idx);
typedef void                       (*blink_host_write_param_slider_real_slider)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_SliderRealIdx sld_idx);
typedef void                       (*blink_host_write_param_uuid)(void*, blink_PluginIdx plugin_idx, blink_ParamIdx param_idx, blink_UUID uuid);
typedef void                       (*blink_host_write_sampler_info)(void*, blink_PluginIdx plugin_idx, blink_SamplerInfo value);
typedef void                       (*blink_host_write_slider_int_default_value)(void*, blink_SliderIntIdx sld_idx, int64_t value);
typedef void                       (*blink_host_write_slider_int_tweaker)(void*, blink_SliderIntIdx sld_idx, blink_TweakerInt tweaker);
typedef void                       (*blink_host_write_slider_real_default_value)(void*, blink_SliderRealIdx sld_idx, float value);
typedef void                       (*blink_host_write_slider_real_tweaker)(void*, blink_SliderRealIdx sld_idx, blink_TweakerReal tweaker);

typedef struct {
	void* usr;
	blink_host_add_env                                 add_env;
	blink_host_add_param_chord                         add_param_chord;
	blink_host_add_param_env                           add_param_env;
	blink_host_add_param_option                        add_param_option;
	blink_host_add_param_slider_int                    add_param_slider_int;
	blink_host_add_param_slider_real                   add_param_slider_real;
	blink_host_add_slider_int                          add_slider_int;
	blink_host_add_slider_real                         add_slider_real;
	blink_host_read_param_env_default_value            read_param_env_default_value;
	blink_host_read_param_env_env                      read_param_env_env;
	blink_host_read_param_option_default_value         read_param_option_default_value;
	blink_host_read_param_slider_int_default_value     read_param_slider_int_default_value;
	blink_host_read_param_slider_real_default_value    read_param_slider_real_default_value;
	blink_host_read_param_slider_real_slider           read_param_slider_real_slider;
	blink_host_write_env_add_flags                     write_env_add_flags;
	blink_host_write_env_default_max                   write_env_default_max;
	blink_host_write_env_default_min                   write_env_default_min;
	blink_host_write_env_default_snap_amount           write_env_default_snap_amount;
	blink_host_write_env_default_value                 write_env_default_value;
	blink_host_write_env_fns                           write_env_fns;
	blink_host_write_env_max_slider                    write_env_max_slider;
	blink_host_write_env_min_slider                    write_env_min_slider;
	blink_host_write_env_step_size_slider              write_env_step_size_slider;
	blink_host_write_env_value_slider                  write_env_value_slider;
	blink_host_write_param_add_flags                   write_param_add_flags;
	blink_host_write_param_add_subparam                write_param_add_subparam;
	blink_host_write_param_env_apply_offset_fn         write_param_env_apply_offset_fn;
	blink_host_write_param_env_clamp_range             write_param_env_clamp_range;
	blink_host_write_param_env_env                     write_param_env_env;
	blink_host_write_param_env_offset_env              write_param_env_offset_env;
	blink_host_write_param_env_override_env            write_param_env_override_env;
	blink_host_write_param_group                       write_param_group;
	blink_host_write_param_icon                        write_param_icon;
	blink_host_write_param_long_desc                   write_param_long_desc;
	blink_host_write_param_manip_delegate              write_param_manip_delegate;
	blink_host_write_param_name                        write_param_name;
	blink_host_write_param_option_add_string           write_param_option_add_string;
	blink_host_write_param_option_default_value        write_param_option_default_value;
	blink_host_write_param_short_name                  write_param_short_name;
	blink_host_write_param_slider_real_apply_offset_fn write_param_slider_real_apply_offset_fn;
	blink_host_write_param_slider_real_offset_env      write_param_slider_real_offset_env;
	blink_host_write_param_slider_real_override_env    write_param_slider_real_override_env;
	blink_host_write_param_slider_real_slider          write_param_slider_real_slider;
	blink_host_write_param_uuid                        write_param_uuid;
	blink_host_write_sampler_info                      write_sampler_info;
	blink_host_write_slider_int_default_value          write_slider_int_default_value;
	blink_host_write_slider_int_tweaker                write_slider_int_tweaker;
	blink_host_write_slider_real_default_value         write_slider_real_default_value;
	blink_host_write_slider_real_tweaker               write_slider_real_tweaker;
} blink_HostFns;

typedef bool (*blink_Analysis_ShouldAbort)(void* host);
typedef void (*blink_Analysis_ReportProgress)(void* host, float progress);

typedef struct {
	blink_Analysis_ShouldAbort should_abort;
	blink_Analysis_ReportProgress report_progress;
} blink_AnalysisCallbacks;

typedef blink_FrameCount (*blink_GetSampleDataCB)(void* host, blink_ChannelCount channel, blink_FrameCount index, blink_FrameCount size, float* buffer);

typedef struct {
	blink_ID id;
	blink_ChannelCount num_channels;
	blink_FrameCount num_frames; 
	// Array of 2 positions for the start and end of the loop.
	// Or null if no loop
	blink_FrameCount* loop_points; 
	blink_SR SR;
	blink_BitDepth bit_depth; 
	void* host;
	blink_GetSampleDataCB get_data;
} blink_SampleInfo;

typedef struct {
	int64_t x, y;
	float value; // currently unused
} blink_WarpPoint;

typedef struct {
	size_t count;
	blink_WarpPoint* points;
} blink_WarpPoints;

// Draw Info
// This is passed in to blink_sampler_draw() as an output argument
// Blockhead may set any of the pointers to null depending on what data it needs from the plugin.
typedef struct {
	// The sample position after being transformed by parameter settings but before time warping
	// has been performed
	double* sculpted_sample_positions; 
	// The sample position after time warping has been performed
	// Blockhead will always pass null if the plugin doesn't have blink_PluginFlags_EnableWarpMarkers
	double* warped_sample_positions; 
	// The block position after being transformed by parameter settings but before time warping
	// has been performed.
	// This will differ from sculpted_sample_positions when the sample rate of the sample is not
	// equal to the song rate
	double* sculpted_block_positions; 
	// The block position after time warping has been performed
	// Blockhead will always pass null if the plugin doesn't have blink_PluginFlags_EnableWarpMarkers
	// This will differ from warped_sample_positions when the sample rate of the sample is not
	// equal to the song rate
	double* warped_block_positions; 
	// The sample position after time warping and other transformations (loop, reverse etc)
	double* final_sample_positions; 
	// The rate of change in the sample position after time warping
	float* waveform_derivatives; 
	// The amplitude after being transformed by parameter settings
	float* amp;
} blink_SamplerDrawInfo;

typedef struct {
	// Blockhead uses these values to inform the user of any latency introduced
	// by the block due to buffering or whatever. Latency compensation is
	// dealt with manually by the end user (for now)
	//
	// A value of -1 means "unknown"
	// If all values are -1, it means the block does not introduce any latency
	//
	// Not all of these need to be filled. Blockhead will use:
	//  - exact_delay if it is set, otherwise
	//  - the (min/max)_delay pair if they are both set, otherwise
	//  - min_delay, otherwise
	//  - max_delay, otherwise
	//  - approximate_delay
	//
	int exact_delay;       // Exact latency (in frames) introduced by the block
	int min_delay;         // Minimum latency (in frames)
	int max_delay;         // Maximum latency (in frames)
	int approximate_delay; // Approximate latency (in frames)
} blink_EffectInstanceInfo;

typedef struct {
	// Increments by 1 each processing vector
	blink_VectorID vector_id;
	// Where are we relative to the left edge of the block?
	blink_Position* positions;
	// Values which have arrived since the previous vector.
	blink_VaryingParamData param_data;
} blink_VaryingData;

typedef struct {
	// This ID increments by at least one every time the uniform data changes.
	// The same uniform data might be passed in for multiple processing vectors,
	// i.e. this id might not change from one vector to the next.
	// Could be used to optimize things like envelope traversals, for example
	// if the parameter state has not changed since the last processing vector
	// then a plugin could continue searching from the previously hit envelope
	// point instead of searching from the beginning
	uint64_t id;
	blink_SR song_rate;
	float scale;
	int64_t data_offset;
	blink_Bool smooth_transitions;
	const blink_WarpPoints* warp_points;
	// May be NULL, in which case plugins should act as if all parameters are default.
	const blink_UniformParamData* param_data;
} blink_UniformData;

typedef struct {
	blink_VaryingData base;
	const blink_SampleInfo* sample_info;
	blink_Bool analysis_ready;
} blink_SamplerVaryingData;

typedef struct {
	blink_UniformData base;
	blink_ChannelMode channel_mode;
} blink_SamplerUniformData;

// The host can call blink_get_param_settings with an instance's blink_UniformParamData
// to retrieve the following parameter settings based on the current parameter values:
//
//  - visiblity of parameters.
//  - frequency response settings.
//
// The host should call blink_get_param_settings and respond accordingly any time the
// value of a blink_ParamFlags_UpdateParamSettings parameter changes.
//
// This can be used to, for example, show or hide parameters based on a switch or mode
// that some option parameter controls.
//
// The plugin must ensure that the pointers in this struct remain valid only until the
// next call to blink_get_param_settings.
typedef struct {
	// Array of parameters which should be visible.
	// Any other parameters should be invisible.
	blink_ParamIdxArray visible_params;
	// Array of frequency response settings.
	// (Plugins may define more than one frequency response though more than one is not
	// currently supported by Blockhead at the time of writing.)
	blink_FrequencyResponseInfoArray frequency_responses;
} blink_ParamSettings;

#ifdef BLINK_EXPORT

#ifdef _WIN32
# define EXPORTED  __declspec( dllexport )
#else
# define EXPORTED
#endif

extern "C"
{
	EXPORTED blink_TempString         blink_get_error_string(blink_Error error);
	EXPORTED blink_PluginInfo         blink_get_plugin_info();
	EXPORTED blink_Error              blink_init(blink_PluginIdx plugin_idx, blink_HostFns host);
	EXPORTED blink_Error              blink_instance_destroy(blink_InstanceIdx instance_idx);
	EXPORTED blink_InstanceIdx        blink_instance_make();
	EXPORTED blink_Error              blink_instance_reset(blink_InstanceIdx instance_idx);
	EXPORTED blink_Error              blink_instance_stream_init(blink_InstanceIdx instance_idx, blink_SR SR);
	EXPORTED blink_Error              blink_terminate();
	EXPORTED blink_UnitIdx            blink_unit_add(blink_InstanceIdx instance_idx);
	EXPORTED blink_Error              blink_unit_reset(blink_UnitIdx unit_idx);
	EXPORTED blink_Error              blink_unit_stream_init(blink_UnitIdx unit_idx, blink_SR SR);

	// Optional.
	EXPORTED blink_ResourceData       blink_get_resource_data(const char* path);

	// Optional.
	// [fr_idx] corresponds to the index of the frequency response in the blink_ParamSettings array.
	// Returns an opaque pointer to some frequency response data that can be used to query the frequency
	// response (this is probably the filter coefficients based on the parameter data.) The plugin must
	// ensure that the returned pointer remains valid only until the next call to
	// blink_get_frequency_response_data().
	EXPORTED const void*              blink_get_frequency_response_data(const blink_UniformParamData* param_data, size_t fr_idx);

	// Optional.
	// [in_x_01]: Input array of [n] frequency values normalized to 0..1.
	// [out_y_01]: Output array of [n] magnitude values normalized to 0..1.
	EXPORTED blink_Error              blink_frequency_response(const void* fr_data, blink_FrameCount n, const float* in_x_01, float* out_y_01);

	// Optional. Plugins only need to provide this if:
	//  - They have parameters which can dynamically appear/disappear.
	//  - They define any frequency responses.
	EXPORTED blink_Error              blink_get_param_settings(const blink_UniformParamData* param_data, blink_ParamSettings* out_settings);

	// EFFECT PLUGIN INTERFACE ----------------------------------------
	EXPORTED blink_Error              blink_effect_process(blink_UnitIdx unit_idx, const blink_VaryingData* varying, const blink_UniformData* uniform, const float* in, float* out);
	EXPORTED blink_EffectInstanceInfo blink_effect_get_info(blink_InstanceIdx instance_idx);

	// SYNTH PLUGIN INTERFACE -----------------------------------------
	EXPORTED blink_Error              blink_synth_process(blink_UnitIdx unit_idx, const blink_VaryingData* varying, const blink_UniformData* uniform, float* out);

	// SAMPLER PLUGIN INTERFACE ---------------------------------------
	// output pointer is aligned on a 16-byte boundary
	// output pointer is an array of size BLINK_VECTOR_SIZE * 2 for non-interleaved L and R channels 
	EXPORTED blink_Error blink_sampler_process(blink_UnitIdx unit_idx, const blink_SamplerVaryingData* varying, const blink_SamplerUniformData* uniform, float* out);

	// Called by the host once per sample only if
	// blink_SamplerInfo::requires_sample_analysis is true
	//
	// This function will be called in a separate thread from everything else.
	//
	// The plugin should periodically call the ShouldAbort callback and stop
	// analysis if it returns true.
	//
	// The plugin should periodically report the completion percentage by
	// calling the ReportProgress callback with a value between 0 and 1.
	//
	// The process() function may be called in the audio thread before
	// analysis has finished. Blockhead will pass in BLINK_FALSE for
	// blink_SampleInfo.analysis_ready until this function returns
	// BLINK_OK.
	//
	// If the plugin allocates any memory for the sample it should
	// be freed when the host calls blink_sampler_sample_deleted().
	EXPORTED blink_AnalysisResult blink_sampler_analyze_sample(void* host, blink_AnalysisCallbacks callbacks, const blink_SampleInfo* sample_info);

	// Called when a sample is deleted by Blockhead. The plugin should free
	// any data associated with the sample.
	//
	// Note that Blockhead may keep samples in memory after the user requests
	// their deletion so this function may not be called immediately.
	//
	// It is the host's responsibility to ensure that this function is not
	// called while process() is still executing.
	EXPORTED blink_Error blink_sampler_sample_deleted(blink_ID sample_id);

	// The host takes care of actually rendering the waveform but relies on
	// the plugin to calculate the waveform position at each pixel.
	EXPORTED blink_Error blink_sampler_draw(const blink_SamplerVaryingData* varying, const blink_SamplerUniformData* uniform, blink_FrameCount n, blink_SamplerDrawInfo* out);
}

#endif
