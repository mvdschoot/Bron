#include "Panels/StatisticsPanel.h"

namespace bron::editor {
void StatisticsPanel::ImGuiContent() {
	ImGui::Text("FPS: %f", 1000.0f / context_.frame_time.GetMilliseconds());

	ImGui::NewLine();
	ImGui::Separator();
	ImGui::NewLine();

	if (ImGui::CollapsingHeader("Meshes", ImGuiTreeNodeFlags_DefaultOpen)) {
		const MeshDrawer::Statistics& stats = RendererStatistics::Meshes();
		ImGui::Indent();
		ImGui::Text("Shaders: %u", stats.shaders);
		ImGui::Text("Materials: %u", stats.materials);
		ImGui::Text("Meshes: %u", stats.meshes);
		ImGui::Text("Draw calls: %u", stats.draw_calls);
		ImGui::Text("Uniform calls: %u", stats.uniform_calls);
		ImGui::Unindent();
	}

	if (ImGui::CollapsingHeader("Quads", ImGuiTreeNodeFlags_DefaultOpen)) {
		const QuadBatcher::Statistics& stats = RendererStatistics::Quads();
		ImGui::Indent();
		ImGui::Text("Quads: %u", stats.quads);
		ImGui::Text("Draw calls: %u", stats.draw_calls);
		ImGui::Unindent();
	}

	if (ImGui::CollapsingHeader("Lines", ImGuiTreeNodeFlags_DefaultOpen)) {
		const LineBatcher::Statistics& stats = RendererStatistics::Lines();
		ImGui::Indent();
		ImGui::Text("Lines: %u", stats.lines);
		ImGui::Text("Draw calls: %u", stats.draw_calls);
		ImGui::Unindent();
	}
}
} // namespace bron::editor
