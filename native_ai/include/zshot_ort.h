// Frozen C-ABI contract for dynamic ONNX Runtime (`onnxruntime.dll`) loader & inference
// (Track 5: native_ai). Loaded dynamically via LoadLibraryW + OrtGetApiBase with zero static ORT link.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ZshotOrtTensorShape {
    int64_t dims[4];
    uint32_t rank; // 1..4
    uint32_t pad;
} ZshotOrtTensorShape;

// Loads onnxruntime.dll (from explicit dll_dir_utf8 if non-empty, else executable dir / ZSHOT_MODELS /
// %LOCALAPPDATA%\Zshot / system PATH) and creates OrtEnv.
// If dll_dir_utf8 ends with ".dll", loads only that exact DLL path without fallback.
// Returns opaque context handle or 0 if onnxruntime.dll unavailable.
uint64_t zshot_ort_init(const uint8_t *dll_dir_utf8, size_t dll_dir_len);
void     zshot_ort_shutdown(uint64_t ort_ctx);
int32_t  zshot_ort_is_available(uint64_t ort_ctx);

// Creates an OrtSession from a UTF-8 .onnx model file path (CPU EP, ORT_ENABLE_ALL, optional intra_op_threads; 0 = auto).
// Returns opaque session handle or 0 on error.
uint64_t zshot_ort_session_create(
    uint64_t ort_ctx,
    const uint8_t *model_path_utf8, size_t model_path_len,
    uint32_t intra_op_threads
);
void     zshot_ort_session_destroy(uint64_t session);

// Writes the session's first input & output tensor names (UTF-8) into caller buffers.
// Returns 1 on success, 0 on invalid session.
int32_t  zshot_ort_session_names(
    uint64_t session,
    uint8_t *in_name_out, size_t in_cap, size_t *in_len_out,
    uint8_t *out_name_out, size_t out_cap, size_t *out_len_out
);

// Runs single-input / single-output float32 inference (covers PP-OCRv6 DBNet det & SVTR/CTC rec).
// If input_name_len == 0 or output_name_len == 0, automatically uses the session's first input/output name.
// Writes output float32 elements into `out_data` and fills `out_shape`.
// Returns total output float32 count written (>=0), or -1 on error, or -(needed_count) if out_cap too small.
int64_t  zshot_ort_run_f32(
    uint64_t ort_ctx,
    uint64_t session,
    const uint8_t *input_name_utf8, size_t input_name_len,
    const float *in_data, size_t in_len,
    const ZshotOrtTensorShape *in_shape,
    const uint8_t *output_name_utf8, size_t output_name_len,
    float *out_data, size_t out_cap,
    ZshotOrtTensorShape *out_shape
);

// Runs single-input / single-output 3D CTC float32 inference ([batch, seq_len, vocab]) and computes
// per-timestep argmax directly on ORT's output buffer with zero large logits copy.
// Writes `batch * seq_len` winning indices into `out_indices` and probabilities into `out_probs`.
// Returns total timesteps written (`batch * seq_len` >= 0), -1 on error, or -(needed_timesteps) if out_cap too small.
int64_t  zshot_ort_run_f32_argmax(
    uint64_t ort_ctx,
    uint64_t session,
    const uint8_t *input_name_utf8, size_t input_name_len,
    const float *in_data, size_t in_len,
    const ZshotOrtTensorShape *in_shape,
    const uint8_t *output_name_utf8, size_t output_name_len,
    uint32_t *out_indices,
    float *out_probs,
    size_t out_cap,
    ZshotOrtTensorShape *out_shape
);

// Writes last human-readable ORT error string (UTF-8) for diagnostics; returns length written.
uint64_t zshot_ort_last_error(uint64_t ort_ctx, uint8_t *out, size_t cap);

// Writes loaded ONNX Runtime version string (e.g. "1.18.1") into out; returns length written.
uint64_t zshot_ort_version(uint64_t ort_ctx, uint8_t *out, size_t cap);

// Writes full UTF-8 path of loaded onnxruntime.dll into out; returns length written.
uint64_t zshot_ort_dll_path(uint64_t ort_ctx, uint8_t *out, size_t cap);

// Writes UTF-8 directory containing the current executable into out; returns length written.
uint64_t zshot_ort_exe_dir(uint8_t *out, size_t cap);

#ifdef __cplusplus
}
#endif
