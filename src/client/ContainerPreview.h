#pragma once

class BlockPos;
class BlockSource;

namespace jades {
struct TargetInfo;

namespace client {

/// Client-side cache for server-authoritative container snapshots.
/// No server Level, BlockSource, or Container object is touched here.
void enableContainerPreview();
void disableContainerPreview();
void resetContainerPreview();

/// Schedules a throttled request when the aimed block is a container and
/// applies the newest matching snapshot to the frame-local target.
void fillContainerPreview(TargetInfo& info, BlockSource& clientRegion, int dimension, BlockPos const& pos);

} // namespace client
} // namespace jades
