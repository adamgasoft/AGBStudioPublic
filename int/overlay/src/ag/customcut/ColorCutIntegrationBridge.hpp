#ifndef slic3r_ColorCutIntegrationBridge_hpp_
#define slic3r_ColorCutIntegrationBridge_hpp_

#include "ColorCutAppearanceSnapshot.hpp"

#include "libslic3r/TriangleMesh.hpp"

#include <optional>
#include <vector>

namespace Slic3r {

class ModelObject;
class ModelVolume;

namespace ColorCut {

class ColorCutAttributeRepository;

namespace IntegrationBridge {

ObjectAppearanceSnapshot build_object_snapshot(
    const ModelObject &object,
    ColorCutAttributeRepository *repository = nullptr);

std::optional<VolumeAppearanceSnapshot> capture_volume_appearance_snapshot(const ModelVolume &volume);

TriangleMesh build_transformed_volume_mesh(const ModelVolume &volume, int instance_index);

void reapply_after_mesh_repair(
    const ModelVolume &source_volume,
    int instance_index,
    ModelVolume &target_volume);

void reapply_after_mesh_repair(
    const VolumeAppearanceSnapshot &snapshot,
    const ModelVolume &source_volume,
    int instance_index,
    ModelVolume &target_volume);

void reapply_after_mesh_repair(
    const VolumeAppearanceSnapshot &snapshot,
    const TriangleMesh &source_mesh,
    ModelVolume &target_volume);

void replicate_external_volume_appearance_data(
    const ModelVolume &source_volume,
    ModelVolume &target_volume,
    ColorCutAttributeRepository *repository = nullptr);

void merge_volume_appearance_data(
    const std::vector<const ModelVolume *> &source_volumes,
    ModelVolume &target_volume,
    ColorCutAttributeRepository *repository = nullptr);

} // namespace IntegrationBridge
} // namespace ColorCut
} // namespace Slic3r

#endif // slic3r_ColorCutIntegrationBridge_hpp_
