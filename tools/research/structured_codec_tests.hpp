#pragma once

namespace flitzzip::research {

// Purpose: Run the native independent exact coordinate and record contracts.
// Inputs: None; deterministic bounded test sources.
// Outputs: Existing diagnostic counts to stdout; throws on any difference.
void run_structured_codec_selftests();

}  // namespace flitzzip::research
