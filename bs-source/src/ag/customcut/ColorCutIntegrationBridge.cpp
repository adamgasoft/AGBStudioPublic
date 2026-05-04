#include "ColorCutIntegrationBridge.hpp"

#include "ColorCutAttributeRepository.hpp"
#include "ColorCutAttributeTransfer.hpp"

#include "libslic3r/Model.hpp"

namespace Slic3r {
namespace ColorCut {
namespace IntegrationBridge {

namespace {

bool volume_snapshot_has_appearance(const VolumeAppearanceSnapshot &snapshot)
{
    for (const TriangleAppearanceRecord &record : snapshot.triangle_records)
        if (!record.payload.empty() || record.triangle_color_pid >= 0)
            return true;
    return false;
}

ColorCutAttributeRepository &resolve_repository(ColorCutAttributeRepository *repository)
{
    return repository != nullptr ? *repository : global_color_cut_attribute_repository();
}

} // namespace

ObjectAppearanceSnapshot build_object_snapshot(const ModelObject &object, ColorCutAttributeRepository *repository)
{
    ColorCutAppearanceSnapshotBuilder snapshot_builder;
    return snapshot_builder.build(object, &resolve_repository(repository));
}

std::optional<VolumeAppearanceSnapshot> capture_volume_appearance_snapshot(const ModelVolume &volume)
{
    ColorCutAppearanceSnapshotBuilder snapshot_builder;
    VolumeAppearanceSnapshot snapshot = snapshot_builder.build_volume(volume);
    if (!volume_snapshot_has_appearance(snapshot))
        return std::nullopt;
    return snapshot;
}

TriangleMesh build_transformed_volume_mesh(const ModelVolume &volume, int instance_index)
{
    TriangleMesh source_mesh(volume.mesh());
    Transform3d  source_transform = volume.get_matrix();
    const ModelObject *source_object = volume.get_object();
    if (source_object != nullptr && instance_index >= 0 && instance_index < static_cast<int>(source_object->instances.size()))
        source_transform = source_object->instances[static_cast<size_t>(instance_index)]->get_transformation().get_matrix_no_offset() * source_transform;
    source_mesh.transform(source_transform, true);
    return source_mesh;
}

void reapply_after_mesh_repair(const VolumeAppearanceSnapshot &snapshot, const TriangleMesh &source_mesh, ModelVolume &target_volume)
{
    if (!volume_snapshot_has_appearance(snapshot))
        return;

    ColorCutAttributeTransfer transfer;
    transfer.reapply_after_mesh_repair(snapshot, source_mesh, target_volume);
}

void reapply_after_mesh_repair(
    const VolumeAppearanceSnapshot &snapshot,
    const ModelVolume &source_volume,
    int instance_index,
    ModelVolume &target_volume)
{
    if (!volume_snapshot_has_appearance(snapshot))
        return;

    reapply_after_mesh_repair(snapshot, build_transformed_volume_mesh(source_volume, instance_index), target_volume);
}

void reapply_after_mesh_repair(const ModelVolume &source_volume, int instance_index, ModelVolume &target_volume)
{
    const std::optional<VolumeAppearanceSnapshot> snapshot = capture_volume_appearance_snapshot(source_volume);
    if (!snapshot.has_value())
        return;

    reapply_after_mesh_repair(*snapshot, source_volume, instance_index, target_volume);
}

void replicate_external_volume_appearance_data(
    const ModelVolume &source_volume,
    ModelVolume &target_volume,
    ColorCutAttributeRepository *repository)
{
    ColorCutAttributeRepository &resolved_repository = resolve_repository(repository);

    if (auto color_data = resolved_repository.get_volume_color_data(source_volume.id().id); color_data.has_value())
        resolved_repository.register_volume_color_data(target_volume.id().id, *color_data);

    if (auto texture_data = resolved_repository.get_texture_data(source_volume.id().id); texture_data.has_value())
        resolved_repository.register_texture_data(target_volume.id().id, *texture_data);
}

void merge_volume_appearance_data(
    const std::vector<const ModelVolume *> &source_volumes,
    ModelVolume &target_volume,
    ColorCutAttributeRepository *repository)
{
    ColorCutAttributeRepository &resolved_repository = resolve_repository(repository);

    target_volume.mmu_segmentation_facets.reset();
    target_volume.mmu_segmentation_facets.reserve(static_cast<int>(target_volume.mesh().its.indices.size()));

    ExternalVolumeColorData merged_color_data;
    bool has_external_color_data = false;

    for (const ModelVolume *volume : source_volumes) {
        if (volume == nullptr)
            continue;

        const std::optional<ExternalVolumeColorData> source_color_data = resolved_repository.get_volume_color_data(volume->id().id);
        if (source_color_data.has_value() && !has_external_color_data) {
            merged_color_data.pid = source_color_data->pid;
            merged_color_data.pindex = source_color_data->pindex;
            has_external_color_data = true;
        }

        for (size_t triangle_index = 0; triangle_index < volume->mesh().its.indices.size(); ++triangle_index) {
            const std::string mmu_tag = volume->mmu_segmentation_facets.get_triangle_as_string(static_cast<int>(triangle_index));
            if (!mmu_tag.empty()) {
                target_volume.mmu_segmentation_facets.set_triangle_from_string(
                    static_cast<int>(merged_color_data.triangle_colors.size()),
                    mmu_tag);
            }

            TriangleColor color_binding;
            color_binding.pid = -1;
            color_binding.indices[0] = -1;
            color_binding.indices[1] = -1;
            color_binding.indices[2] = -1;

            if (source_color_data.has_value()) {
                if (triangle_index < source_color_data->triangle_colors.size() && source_color_data->triangle_colors[triangle_index].pid >= 0) {
                    color_binding = source_color_data->triangle_colors[triangle_index];
                } else if (source_color_data->pid >= 0 && source_color_data->pindex >= 0) {
                    color_binding.pid = source_color_data->pid;
                    color_binding.indices[0] = source_color_data->pindex;
                    color_binding.indices[1] = source_color_data->pindex;
                    color_binding.indices[2] = source_color_data->pindex;
                }
            }

            merged_color_data.triangle_colors.emplace_back(color_binding);
        }
    }

    target_volume.mmu_segmentation_facets.shrink_to_fit();
    if (has_external_color_data)
        resolved_repository.register_volume_color_data(target_volume.id().id, std::move(merged_color_data));
}

} // namespace IntegrationBridge
} // namespace ColorCut
} // namespace Slic3r
