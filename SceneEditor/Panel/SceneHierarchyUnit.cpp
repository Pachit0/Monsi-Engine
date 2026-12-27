#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>
#include <MonsiMath.h>

#include "MonsiKeyCodes.h"
#include "Scripts/CameraControllerScript.h"
#include "Scripts/CameraFollowScript.h"
#include "Scripts/PlayerControllerScript.h"
#include "SceneHierarchyUnit.h"
#include "RenderInitializator.h"
#include "MeshBuilder.h"
#include "Components.h"
#include "glm/gtc/type_ptr.hpp"
#include "SceneCamera.h"
#include "PlatformUtilities.h"
#include "Engine.h"
#include "Renderer3D.h"
#include "AudioClip.h"

namespace Monsi {

	static std::string ToLowerCopy(const std::string& text)
	{
		std::string result = text;

		for (char& character : result)
		{
			character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
		}

		return result;
	}

	static entt::entity s_PendingChild = entt::null;
	static entt::entity s_PendingParent = entt::null;

	struct Vec3ControlParams {
		const std::string& label = "null";
		glm::vec3& values;
		float resetValue = 0.0f;
		float columnWidth = 100.0f;
		float dragSpeed = 0.1f;
		float minVal = 0.0f;
		float maxVal = 0.0f;
	};

	static void DrawVec3Control(Vec3ControlParams params)
	{
		ImGuiIO& io = ImGui::GetIO();
		auto boldFont = io.Fonts->Fonts[1];

		ImGui::PushID(params.label.c_str());

		ImGuiTableFlags tableFlags = ImGuiTableFlags_SizingFixedFit;
		if (!ImGui::BeginTable("##Vec3ControlTable", 2, tableFlags)) {
			ImGui::PopID();
			return;
		}
		ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, params.columnWidth);
		ImGui::TableSetupColumn("Controls", ImGuiTableColumnFlags_WidthStretch);

		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 3.0f, 2.0f });
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 3.0f,3.0f });

		float lineHeight = ImGui::GetFrameHeight();
		ImVec2 buttonSize = { lineHeight + 3.0f, lineHeight };

		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text(params.label.c_str());

		ImGui::TableSetColumnIndex(1);

		ImGui::PushFont(boldFont);

		if (ImGui::Button("X", buttonSize)) {
			params.values.x = params.resetValue;
		}

		ImGui::PopFont();

		ImGui::SameLine();
		ImGui::DragFloat("##X", &params.values.x, params.dragSpeed, params.minVal, params.maxVal, "%.4f");

		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(1);

		ImGui::PushFont(boldFont);

		if (ImGui::Button("Y", buttonSize)) {
			params.values.y = params.resetValue;
		}

		ImGui::PopFont();

		ImGui::SameLine();
		ImGui::DragFloat("##Y", &params.values.y, params.dragSpeed, params.minVal, params.maxVal, "%.4f");

		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(1);

		ImGui::PushFont(boldFont);

		if (ImGui::Button("Z", buttonSize)) {
			params.values.z = params.resetValue;
		}

		ImGui::PopFont();

		ImGui::SameLine();
		ImGui::DragFloat("##Z", &params.values.z, params.dragSpeed, params.minVal, params.maxVal, "%.4f");

		ImGui::PopStyleVar(4);

		ImGui::EndTable();

		ImGui::PopID();
	}

	template<typename T, typename Function>
	void DrawComponent(const std::string& label, Entity& entity, Function function, bool isRemovable = true) {
		if (entity.HasComponent<T>()) {
			const ImGuiTreeNodeFlags treeNodeFlags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth |
				ImGuiTreeNodeFlags_AllowOverlap | ImGuiTreeNodeFlags_FramePadding;

			ImVec2 contentRegionAvail = ImGui::GetContentRegionAvail();

			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 3.0f,3.0f });
			float lineHeight = ImGui::GetFrameHeight();

			ImGui::Separator();

			bool opened = ImGui::TreeNodeEx((void*)typeid(T).hash_code(), treeNodeFlags, label.c_str());
			auto& component = entity.GetComponent<T>();

			ImGui::PopStyleVar(1);

			ImGui::SameLine(contentRegionAvail.x - lineHeight * 0.25f);

			ImGui::PushID(label.c_str());
			if (ImGui::Button("...")) {
				ImGui::OpenPopup("Settings");
			}

			bool RemoveComponent = false;

			if (ImGui::BeginPopup("Settings")) {
				if (isRemovable) {
					if (ImGui::MenuItem("Remove Component")) {
						RemoveComponent = true;
					}
				}
				ImGui::EndPopup();
			}
			ImGui::PopID();

			if (opened) {
				function(component);
				ImGui::TreePop();
			}

			if (RemoveComponent && isRemovable) {
				entity.RemoveComponent<T>();
			}
		}
	}

	SceneHierarchyUnit::SceneHierarchyUnit(const Reference<Scene>& scene)
	{
		SetContext(scene);
	}

	void SceneHierarchyUnit::SetContext(const Reference<Scene>& scene)
	{
		m_Scene = scene;
		m_Selected = {};
	}

	void SceneHierarchyUnit::OnImGuiRender()
	{
		ImGui::BeginMainMenuBar();
		DrawOptionsMenu();
		ImGui::EndMainMenuBar();

		ImGui::Begin("Hierarchy");

		if (m_Scene)
		{
			std::vector<entt::entity> rootEntities;
			for (auto entity : m_Scene->m_Registry.view<entt::entity>())
			{
				Entity ent{ entity, m_Scene.get() };
				if (!ent.HasComponent<TagComponent>())
					continue;

				if (ent.HasComponent<RelationshipComponent>() && ent.GetComponent<RelationshipComponent>().Parent != entt::null)
					continue;

				rootEntities.push_back(entity);
			}

			for (auto entity : rootEntities)
				DrawEntityNode(Entity{ entity, m_Scene.get() });

			ImVec2 dropAreaSize = ImGui::GetContentRegionAvail();
			if (dropAreaSize.y > 1.0f)
			{
				ImGui::Dummy(dropAreaSize);
				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MONSI_ENTITY"))
					{
						s_PendingChild = *(const entt::entity*)payload->Data;
						s_PendingParent = entt::null;
					}
					ImGui::EndDragDropTarget();
				}
			}

			if (s_PendingChild != entt::null)
			{
				if (m_Scene->m_Registry.valid(s_PendingChild))
				{
					Entity child{ s_PendingChild, m_Scene.get() };
					if (s_PendingParent == entt::null)
					{
						child.RemoveParent(true);
					}
					else if (m_Scene->m_Registry.valid(s_PendingParent))
					{
						child.SetParent(Entity{ s_PendingParent, m_Scene.get() }, true);
					}
				}

				s_PendingChild = entt::null;
				s_PendingParent = entt::null;
			}
		}

		if (ImGui::BeginPopupContextWindow(0, ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
			if (ImGui::BeginMenu("Create Entity")) {
				if (ImGui::MenuItem("Empty")) {
					m_Scene->CreateEntityEmpty();
				}
				if (ImGui::MenuItem("Transform")) {
					m_Scene->CreateEntity();
				}
				ImGui::EndMenu();
			}
			ImGui::EndPopup();
		}

		if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered())
		{
			m_Selected = {};
		}

		ImGui::End();

		DrawAnimatedModelWindow();
		DrawInfoWindow();
		DrawSettingsWindow();

		ImGui::Begin("Properties");

		static bool openModelSettingsModal = false;
		static bool openAnimatedModelSettingsModal = false;
		static bool openAudioClipSettingsModal = false;
		static Monsi::ModelImportSettings pendingSettings;

		if (m_Selected) {
			DrawComponents(m_Selected);

			if (ImGui::BeginPopupContextWindow(0, ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
				if (ImGui::BeginMenu("Add Component")) {
					if (!m_Selected.HasComponent<CameraComponent>()) {
						if (ImGui::MenuItem("Camera")) {
							m_Selected.AddComponent<CameraComponent>();
							if (!m_Selected.HasComponent<TransformComponent>()) {
								m_Selected.AddComponent<TransformComponent>();
							}
							ImGui::CloseCurrentPopup();
						}
					}

					if (ImGui::MenuItem("Audio Clip")) {
						openAudioClipSettingsModal = true;
						ImGui::CloseCurrentPopup();
					}

					if (RenderSystem::GetActiveType() == RenderTypeEnum::Renderer2D) {
						if (ImGui::MenuItem("Sprite Renderer")) {
							m_Selected.AddComponent<SpriteRendererComponent>();
							ImGui::CloseCurrentPopup();
						}
					}
					else {
						if (!m_Selected.HasComponent<StaticMeshComponent>()) {
							if (ImGui::BeginMenu("Mesh")) {
								if (ImGui::MenuItem("Sphere")) {
									m_Selected.AddComponent<StaticMeshComponent>(MeshBuilder::Create(SphereParams{}, Monsi::CreateReference<Monsi::Material>()));
									ImGui::CloseCurrentPopup();
								}
								if (ImGui::MenuItem("Torus")) {
									m_Selected.AddComponent<StaticMeshComponent>(MeshBuilder::Create(TorusParams{}, Monsi::CreateReference<Monsi::Material>()));
									ImGui::CloseCurrentPopup();
								}
								if (ImGui::MenuItem("Cube")) {
									m_Selected.AddComponent<StaticMeshComponent>(MeshBuilder::Create(CubeParams{}, Monsi::CreateReference<Monsi::Material>()));
									ImGui::CloseCurrentPopup();
								}
								if (ImGui::MenuItem("Cylinder")) {
									m_Selected.AddComponent<StaticMeshComponent>(MeshBuilder::Create(CylinderParams{}, Monsi::CreateReference<Monsi::Material>()));
									ImGui::CloseCurrentPopup();
								}
								if (ImGui::MenuItem("Cone")) {
									m_Selected.AddComponent<StaticMeshComponent>(MeshBuilder::Create(ConeParams{}, Monsi::CreateReference<Monsi::Material>()));
									ImGui::CloseCurrentPopup();
								}
								ImGui::EndMenu();
							}
						}

						bool canAddPointLight = !m_Selected.HasComponent<PointLightComponent>();
						bool canAddDirLight = !m_Selected.HasComponent<DirectionalLightComponent>();

						if (canAddPointLight || canAddDirLight) {
							if (ImGui::BeginMenu("Light")) {
								if (canAddPointLight) {
									if (ImGui::MenuItem("Point Light")) {
										m_Selected.AddComponent<PointLightComponent>();
										ImGui::CloseCurrentPopup();
									}
								}
								if (canAddDirLight || !m_Scene->m_Registry.view<DirectionalLightComponent>().empty()) {
									if (ImGui::MenuItem("Directional Light")) {
										m_Selected.AddComponent<DirectionalLightComponent>();
										ImGui::CloseCurrentPopup();
									}
								}
								ImGui::EndMenu();
							}
						}

						bool sceneHasShadowMap = !m_Scene->m_Registry.view<ShadowMapComponent>().empty();
						bool sceneHasSkyBox = !m_Scene->m_Registry.view<SkyBoxComponent>().empty();
						bool sceneHasSSAO = !m_Scene->m_Registry.view<SSAOComponent>().empty();

						if (!sceneHasShadowMap && !m_Selected.HasComponent<ShadowMapComponent>()) {
							if (ImGui::MenuItem("ShadowMap")) {
								m_Selected.AddComponent<ShadowMapComponent>(ShadowMap::Create(4096, 4096));
								ImGui::CloseCurrentPopup();
							}
						}

						if (!sceneHasSSAO && !m_Selected.HasComponent<SSAOComponent>()) {
							if (ImGui::MenuItem("SSAO")) {
								m_Selected.AddComponent<SSAOComponent>(SSAO::Create());
								ImGui::CloseCurrentPopup();
							}
						}

						if (!sceneHasSkyBox) {
							if (ImGui::MenuItem("SkyBox")) {
								std::string path = FileDialogs::OpenFile("Image (*.png)\0*.png\0");
								if (!path.empty()) {
									auto cubeMap = CubeMapTexture::Create(path);
									m_Selected.AddComponent<SkyBoxComponent>(cubeMap, path);
								}
								ImGui::CloseCurrentPopup();
							}
							ImGui::SetItemTooltip("Only supports single file sky box from the UI. The API supports both!");
						}

						if (!m_Selected.HasComponent<TransformComponent>()) {
							if (ImGui::MenuItem("Transform")) {
								m_Selected.AddComponent<TransformComponent>();
								ImGui::CloseCurrentPopup();
							}
						}

						if (!m_Selected.HasComponent<TagComponent>()) {
							if (ImGui::MenuItem("Tag")) {
								m_Selected.AddComponent<TagComponent>();
								ImGui::CloseCurrentPopup();
							}
						}

						if (!m_Selected.HasComponent<StaticModelComponent>()) {
							if (ImGui::MenuItem("Model")) {
								openModelSettingsModal = true;
								ImGui::CloseCurrentPopup();
							}
						}

						if (!m_Selected.HasComponent<AnimatedModelComponent>()) {
							if (ImGui::MenuItem("Animated Model")) {
								openAnimatedModelSettingsModal = true;
								ImGui::CloseCurrentPopup();
							}
						}
					}
					ImGui::EndMenu();
				}

				if (!m_Selected.HasComponent<NativeScriptComponent>() &&
					!m_Selected.HasComponent<SSAOComponent>() &&
					!m_Selected.HasComponent<ShadowMapComponent>() &&
					!m_Selected.HasComponent<SkyBoxComponent>() &&
					!m_Selected.HasComponent<DirectionalLightComponent>())
				{
					if (ImGui::BeginMenu("Add Script")) {
						if (ImGui::MenuItem("Player Controller")) {
							m_Selected.AddComponent<Monsi::NativeScriptComponent>().Bind<Monsi::PlayerControllerScript>();
							ImGui::CloseCurrentPopup();
						}

						if (m_Selected.HasComponent<CameraComponent>()) {
							if (ImGui::MenuItem("Camera Controller")) {
								m_Selected.AddComponent<Monsi::NativeScriptComponent>().Bind<Monsi::CameraControllerScript>();
								ImGui::CloseCurrentPopup();
							}

							if (ImGui::MenuItem("Camera Follow")) {
								m_Selected.AddComponent<Monsi::NativeScriptComponent>().Bind<Monsi::CameraFollowScript>();
								ImGui::CloseCurrentPopup();
							}
						}

						ImGui::EndMenu();
					}
				}

				ImGui::EndPopup();
			}

			if (openModelSettingsModal) {
				ImGui::OpenPopup("Model Import Settings");
				openModelSettingsModal = false;
			}

			if (openAnimatedModelSettingsModal) {
				ImGui::OpenPopup("Animated Model Import Settings");
				openAnimatedModelSettingsModal = false;
			}

			if (openAudioClipSettingsModal) {
				ImGui::OpenPopup("Audio Clip Settings");
				openAudioClipSettingsModal = false;
			}

			if (ImGui::BeginPopupModal("Audio Clip Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
				ImGui::Text("Configure Audio Clip Settings:");
				ImGui::Separator();

				if (ImGui::Button("Browse & Import", ImVec2(130, 0))) {
					std::string path = FileDialogs::OpenFile("AudioClip (*.wav)\0*.wav\0");
					if (!path.empty()) {
						auto audio = CreateReference<AudioClip>(path);
						m_Selected.AddComponent<AudioClipComponent>(audio, path);
					}
					ImGui::CloseCurrentPopup();
				}

				ImGui::SameLine();

				if (ImGui::Button("Cancel", ImVec2(100, 0))) {
					ImGui::CloseCurrentPopup();
				}

				ImGui::EndPopup();
			}

			if (ImGui::BeginPopupModal("Model Import Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
				ImGui::Text("Configure Model Import Flags:");
				ImGui::Separator();

				ImGui::Checkbox("Flip UVs", &pendingSettings.FlipUVs);
				ImGui::Checkbox("Generate Smooth Normals", &pendingSettings.GenSmoothNormals);
				ImGui::Checkbox("Calculate Tangent Space", &pendingSettings.CalcTangentSpace);

				ImGui::Separator();

				if (ImGui::Button("Browse & Import", ImVec2(130, 0))) {
					std::string path = FileDialogs::OpenFile("3D Model (*.obj;*.fbx;*.gltf)\0*.obj;*.fbx;*.gltf\0");
					if (!path.empty()) {
						auto model = CreateReference<Monsi::StaticModel>(path, pendingSettings);
						m_Selected.AddComponent<StaticModelComponent>(model);
					}
					ImGui::CloseCurrentPopup();
				}

				ImGui::SameLine();

				if (ImGui::Button("Cancel", ImVec2(100, 0))) {
					ImGui::CloseCurrentPopup();
				}

				ImGui::EndPopup();
			}

			if (ImGui::BeginPopupModal("Animated Model Import Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
				ImGui::Text("Configure Model Import Flags:");
				ImGui::Separator();

				ImGui::Checkbox("Flip UVs", &pendingSettings.FlipUVs);
				ImGui::Checkbox("Generate Smooth Normals", &pendingSettings.GenSmoothNormals);
				ImGui::Checkbox("Calculate Tangent Space", &pendingSettings.CalcTangentSpace);

				ImGui::Separator();

				if (ImGui::Button("Browse & Import", ImVec2(130, 0))) {
					std::string path = FileDialogs::OpenFile("3D Model (*.obj;*.fbx;*.gltf)\0*.obj;*.fbx;*.gltf\0");
					if (!path.empty()) {
						auto model = CreateReference<Monsi::AnimatedModel>(path, pendingSettings);
						m_Selected.AddComponent<AnimatedModelComponent>(model);
					}
					ImGui::CloseCurrentPopup();
				}

				ImGui::SameLine();

				if (ImGui::Button("Cancel", ImVec2(100, 0))) {
					ImGui::CloseCurrentPopup();
				}

				ImGui::EndPopup();
			}
		}

		ImGui::End();
	}

	void SceneHierarchyUnit::DrawEntityNode(Entity entity)
	{
		auto& tag = entity.GetComponent<TagComponent>().Tag;

		std::vector<entt::entity> children;
		if (entity.HasComponent<RelationshipComponent>())
			children = entity.GetComponent<RelationshipComponent>().Children;

		ImGuiTreeNodeFlags flags = ((m_Selected == entity) ? ImGuiTreeNodeFlags_Selected : 0) | ImGuiTreeNodeFlags_OpenOnArrow;
		flags |= ImGuiTreeNodeFlags_SpanAvailWidth;
		if (children.empty())
			flags |= ImGuiTreeNodeFlags_Leaf;

		bool opened = ImGui::TreeNodeEx((void*)(uint64_t)(uint32_t)entity, flags, tag.c_str());
		if (ImGui::IsItemClicked())
		{
			m_Selected = entity;
		}

		if (ImGui::BeginDragDropSource())
		{
			entt::entity draggedHandle = entity;
			ImGui::SetDragDropPayload("MONSI_ENTITY", &draggedHandle, sizeof(entt::entity));
			ImGui::TextUnformatted(tag.c_str());
			ImGui::EndDragDropSource();
		}

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MONSI_ENTITY"))
			{
				s_PendingChild = *(const entt::entity*)payload->Data;
				s_PendingParent = entity;
			}
			ImGui::EndDragDropTarget();
		}

		bool entityDeleted = false;
		bool createChild = false;
		if (ImGui::BeginPopupContextItem())
		{
			if (ImGui::MenuItem("Create Child"))
				createChild = true;

			if (ImGui::MenuItem("Delete Entity"))
				entityDeleted = true;

			ImGui::EndPopup();
		}

		if (opened)
		{
			for (auto child : children)
			{
				if (m_Scene->m_Registry.valid(child) && m_Scene->m_Registry.all_of<TagComponent>(child))
					DrawEntityNode(Entity{ child, m_Scene.get() });
			}

			ImGui::TreePop();
		}

		if (createChild)
		{
			Entity child = m_Scene->CreateEntity("Child");
			child.SetParent(entity, false);
		}

		if (entityDeleted)
		{
			m_Scene->RemoveEntity(entity);

			if (m_Selected && !m_Scene->m_Registry.valid((entt::entity)m_Selected))
				m_Selected = {};
		}

	}

	void SceneHierarchyUnit::DrawComponents(Entity entity)
	{
		if (entity.HasComponent<TagComponent>()) {
			auto& tag = entity.GetComponent<TagComponent>().Tag;

			char buffer[512];
			memset(buffer, 0, sizeof(buffer));
			strncpy(buffer, tag.c_str(), sizeof(buffer) - 1);
			buffer[sizeof(buffer) - 1] = '\0';

			if (ImGui::InputText("##xxTag", buffer, sizeof(buffer))) {
				tag = std::string(buffer);
			}
		}

		DrawComponent<TransformComponent>("Transform", entity, [&](auto& component) {
			DrawVec3Control({ "Translation", component.Translation });

			static Entity LastRotationEntity;
			static glm::vec3 EulerDegrees = glm::vec3(0.0f);

			if (entity != LastRotationEntity) {
				EulerDegrees = glm::degrees(glm::eulerAngles(component.Rotation));
				LastRotationEntity = entity;
			}

			glm::vec3 actualEuler = glm::degrees(glm::eulerAngles(component.Rotation));

			glm::vec3 beforeEdit = EulerDegrees;

			DrawVec3Control({ "Rotation", EulerDegrees });

			if (EulerDegrees != beforeEdit) {
				component.Rotation = glm::quat(glm::radians(EulerDegrees));

				if (entity.HasComponent<NativeScriptComponent>()) {
					auto& nsc = entity.GetComponent<NativeScriptComponent>();
					if (auto* camScript = nsc.GetScriptAs<CameraControllerScript>()) {
						camScript->SetYawPitchRoll(EulerDegrees.y, EulerDegrees.x, EulerDegrees.z);
					}
				}
			}
			else {
				EulerDegrees = actualEuler;
			}

			DrawVec3Control({ .label = "Scale", .values = component.Scale, .resetValue = 1.0f, .minVal = 0.001f, .maxVal = 1000.0f });
			}, false);

		DrawComponent<SpriteRendererComponent>("Sprite Renderer", entity, [](auto& component) {
			ImGui::ColorEdit4("Color", glm::value_ptr(component.Color));
			});

		DrawComponent<SSAOComponent>("SSAO", entity, [](auto& component) {
			ImGui::DragInt("Kernel Size", &component.Settings.KernelSize, 1, 1, 64);
			ImGui::DragFloat("Radius", &component.Settings.Radius, 0.01f, 0.01f, 10.0f, "%.3f");
			ImGui::DragFloat("Bias", &component.Settings.Bias, 0.001f, 0.0f, 1.0f, "%.4f");
			ImGui::DragFloat("Intensity", &component.Settings.Intensity, 0.05f, 0.1f, 10.0f, "%.2f");
			if (ImGui::Button("Reset")) {
				const SSAOSettings defaults;
				component.Settings.KernelSize = defaults.KernelSize;
				component.Settings.Radius = defaults.Radius;
				component.Settings.Bias = defaults.Bias;
				component.Settings.Intensity = defaults.Intensity;
			}
			});

		DrawComponent<ShadowMapComponent>("ShadowMap", entity, [](auto& component) {
			ImGui::DragFloat("Size", &component.Settings.OrthoSize, 1.0f, 0.1f, 1000.0f);
			ImGui::DragFloat("Intensity", &component.Settings.ShadowIntensity, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("Distance", &component.Settings.LightDistance, 1.0f, 0.1f, 10000.0f);
			ImGui::DragFloat("Near", &component.Settings.NearPlane, 0.01f, -100000.0f, component.Settings.FarPlane - 0.01f);
			ImGui::DragFloat("Far", &component.Settings.FarPlane, 1.0f, component.Settings.NearPlane + 0.01f, 100000.0f);

			const int resolutions[] = { 512, 1024, 2048, 4096, 8192 };
			const char* resolutionLabels[] = { "512x512", "1024x1024", "2048x2048", "4096x4096", "8192x8192" };

			std::string currentLabel = std::to_string(component.Settings.Width) + "x" + std::to_string(component.Settings.Height);
			int currentIndex = -1;

			for (int i = 0; i < 5; i++) {
				if (component.Settings.Width == resolutions[i] && component.Settings.Height == resolutions[i]) {
					currentIndex = i;
					currentLabel = resolutionLabels[i];
					break;
				}
			}

			if (ImGui::BeginCombo("Resolution", currentLabel.c_str())) {
				for (int i = 0; i < 5; i++) {
					bool isSelected = (currentIndex == i);
					if (ImGui::Selectable(resolutionLabels[i], isSelected)) {
						component.Settings.Width = resolutions[i];
						component.Settings.Height = resolutions[i];
					}

					if (isSelected) {
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			});

		DrawComponent<SkyBoxComponent>("Skybox", entity, [](auto& component) {
			});

		DrawComponent<DirectionalLightComponent>("Directional Light", entity, [](auto& component) {
			DrawVec3Control({ .label = "Direction", .values = component.Direction, .dragSpeed = 0.01f, .minVal = -1.0f, .maxVal = 1.0f });
			ImGui::ColorEdit3("Color", glm::value_ptr(component.Color));
			ImGui::DragFloat("Intensity", &component.Intensity, 0.01f, 0.0f, 50.0f);
			});

		DrawComponent<PointLightComponent>("Point Light", entity, [](auto& component) {
			ImGui::ColorEdit3("Color", glm::value_ptr(component.Color));
			ImGui::DragFloat("Radius", &component.Radius, 0.1f, 0.01f, 1000.0f);
			ImGui::DragFloat("Intensity", &component.Intensity, 0.01f, 0.0f, 50.0f);
			});

		DrawComponent<StaticMeshComponent>("Mesh", entity, [](auto& component) {
			auto& material = component.MeshAsset->GetMaterial();
			ImGui::ColorEdit3("Ambient Color", glm::value_ptr(material->AmbientColor));
			ImGui::ColorEdit3("Diffuse Color", glm::value_ptr(material->DiffuseColor));
			ImGui::ColorEdit3("Specular Color", glm::value_ptr(material->SpecularColor));
			ImGui::DragFloat("Shininess", &material->Shininess, 1.0f, 1.0f, 256.0f);
			});

		DrawComponent<StaticModelComponent>("Model", entity, [](auto& component) {
			auto& materialVector = component.ModelAsset->GetMeshes();
			int count = materialVector.size();
			ImGui::Text("Number of meshes used: %d", count);

			ModelImportSettings settings = component.ModelAsset->GetModelSettings();
			bool settingsChanged = false;

			settingsChanged |= ImGui::Checkbox("Flip UVs", &settings.FlipUVs);
			settingsChanged |= ImGui::Checkbox("Gen Smooth Normals", &settings.GenSmoothNormals);
			settingsChanged |= ImGui::Checkbox("Calc Tangent Space", &settings.CalcTangentSpace);
			settingsChanged |= ImGui::Checkbox("Pre-transform Vertices", &settings.PreTransformVertices);
			settingsChanged |= ImGui::Checkbox("Make Left Handed", &settings.MakeLeftHanded);
			settingsChanged |= ImGui::Checkbox("Flip Winding Order", &settings.FlipWindingOrder);

			const char* coordSystems[] = { "Default (Assimp)", "OpenGL (Right-Handed Y-Up)", "DirectX (Left-Handed Y-Up)", "Blender / Z-Up" };
			int currentCoordSystem = settings.CoordinateSystem;
			if (ImGui::Combo("Coordinate System", &currentCoordSystem, coordSystems, IM_ARRAYSIZE(coordSystems))) {
				settings.CoordinateSystem = currentCoordSystem;
				settingsChanged = true;
			}

			if (settingsChanged || ImGui::Button("Reload Model")) {
				std::string path = component.ModelAsset->GetFilePath();
				if (!path.empty()) {
					component.ModelAsset->LoadModel(path, settings);
				}
			}
			});

		DrawComponent<AnimatedModelComponent>("Animated Model", entity, [](auto& component) {
			auto& materialVector = component.ModelAsset->GetMeshes();
			int count = materialVector.size();
			ImGui::Text("Number of meshes used: %d", count);

			ModelImportSettings settings = component.ModelAsset->GetModelSettings();
			bool settingsChanged = false;

			settingsChanged |= ImGui::Checkbox("Flip UVs", &settings.FlipUVs);
			settingsChanged |= ImGui::Checkbox("Gen Smooth Normals", &settings.GenSmoothNormals);
			settingsChanged |= ImGui::Checkbox("Calc Tangent Space", &settings.CalcTangentSpace);
			//	settingsChanged |= ImGui::Checkbox("Pre-transform Vertices", &settings.PreTransformVertices);
			settingsChanged |= ImGui::Checkbox("Make Left Handed", &settings.MakeLeftHanded);
			settingsChanged |= ImGui::Checkbox("Flip Winding Order", &settings.FlipWindingOrder);

			const char* coordSystems[] = { "Default (Assimp)", "OpenGL (Right-Handed Y-Up)", "DirectX (Left-Handed Y-Up)", "Blender / Z-Up" };
			int currentCoordSystem = settings.CoordinateSystem;
			if (ImGui::Combo("Coordinate System", &currentCoordSystem, coordSystems, IM_ARRAYSIZE(coordSystems))) {
				settings.CoordinateSystem = currentCoordSystem;
				settingsChanged = true;
			}

			if (settingsChanged || ImGui::Button("Reload Model")) {
				std::string path = component.ModelAsset->GetFilePath();
				if (!path.empty()) {
					component.ModelAsset->LoadModel(path, settings);
					component.ManualBlend = false;
					component.TargetAnimation = -1;
				}
			}
			});

		DrawComponent<NativeScriptComponent>("Script Component", entity, [&](auto& component) {
			if (auto* playerScript = component.GetScriptAs<PlayerControllerScript>()) {
				ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "PlayerControllerScript");
				ImGui::Separator();
				ImGui::TextDisabled("(script type has no exposed properties)");
			}
			else if (auto* camScript = component.GetScriptAs<CameraControllerScript>()) {
				ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "CameraControllerScript");
				ImGui::Separator();

				const char* lookModeNames[] = { "Right Click", "FPS" };
				int currentMode = (int)camScript->GetLookMode();

				if (ImGui::BeginCombo("Look Mode", lookModeNames[currentMode])) {
					for (int i = 0; i < 2; i++) {
						bool selected = (currentMode == i);
						if (ImGui::Selectable(lookModeNames[i], selected)) {
							camScript->SetLookMode((CameraControllerScript::LookMode)i);
						}
						if (selected) {
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}

				glm::vec3 scriptYawPitchRoll = camScript->GetYawPitchRoll();
				ImGui::Text("Yaw: %.2f  Pitch: %.2f  Roll: %.2f", scriptYawPitchRoll.x, scriptYawPitchRoll.y, scriptYawPitchRoll.z);
			}
			else if (auto* followScript = component.GetScriptAs<CameraFollowScript>()) {
				ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "CameraFollowScript");
				ImGui::Separator();

				Entity currentTarget = followScript->GetTarget();
				std::string currentTargetName = "None";
				if (currentTarget && currentTarget.HasComponent<TagComponent>()) {
					currentTargetName = currentTarget.GetComponent<TagComponent>().Tag;
				}

				if (ImGui::BeginCombo("Target", currentTargetName.c_str())) {
					bool isNoneSelected = !currentTarget;
					if (ImGui::Selectable("None", isNoneSelected)) {
						followScript->SetTarget({});
					}
					if (isNoneSelected) {
						ImGui::SetItemDefaultFocus();
					}

					if (m_Scene) {
						for (auto entHandle : m_Scene->m_Registry.view<entt::entity>()) {
							Entity ent{ entHandle, m_Scene.get() };

							if (ent == entity)
								continue;

							if (ent.HasComponent<SSAOComponent>() ||
								ent.HasComponent<ShadowMapComponent>() ||
								ent.HasComponent<SkyBoxComponent>() ||
								ent.HasComponent<DirectionalLightComponent>())
							{
								continue;
							}

							if (ent.HasComponent<TagComponent>()) {
								std::string tagName = ent.GetComponent<TagComponent>().Tag;
								bool isSelected = (currentTarget == ent);

								if (ImGui::Selectable(tagName.c_str(), isSelected)) {
									followScript->SetTarget(ent);
								}

								if (isSelected) {
									ImGui::SetItemDefaultFocus();
								}
							}
						}
					}
					ImGui::EndCombo();
				}

				bool lookAt = followScript->GetLookAtTarget();
				if (ImGui::Checkbox("Look At Target", &lookAt)) {
					followScript->SetLookAtTarget(lookAt);
				}

				if (lookAt) {
					glm::vec3 lookOffset = followScript->GetLookAtOffset();
					if (ImGui::DragFloat3("Look At Offset", glm::value_ptr(lookOffset), 0.1f)) {
						followScript->SetLookAtOffset(lookOffset);
					}
				}

				float posSpeed = followScript->GetPositionSmoothSpeed();
				if (ImGui::DragFloat("Position Smooth Speed", &posSpeed, 0.1f, 0.0f, 100.0f, "%.1f")) {
					followScript->SetPositionSmoothSpeed(posSpeed);
				}

				float rotSpeed = followScript->GetRotationSmoothSpeed();
				if (ImGui::DragFloat("Rotation Smooth Speed", &rotSpeed, 0.1f, 0.0f, 100.0f, "%.1f")) {
					followScript->SetRotationSmoothSpeed(rotSpeed);
				}

				glm::vec3 posOffset = followScript->GetPositionOffset();
				if (ImGui::DragFloat3("Position Offset", glm::value_ptr(posOffset), 0.1f)) {
					followScript->SetPositionOffset(posOffset);
				}

				if (!lookAt) {
					glm::vec3 rotOffsetEuler = glm::degrees(glm::eulerAngles(followScript->GetRotationOffset()));
					if (ImGui::DragFloat3("Rotation Offset (Deg)", glm::value_ptr(rotOffsetEuler), 0.5f)) {
						followScript->SetRotationOffset(glm::quat(glm::radians(rotOffsetEuler)));
					}
				}
			}
			else {
				ImGui::TextDisabled("(script type has no exposed properties)");
			}
			});

			DrawComponent<AudioClipComponent>("Audio Clip", entity, [this, entity](auto& component) {
				std::string fileLabel = "None";
				if (!component.FilePath.empty()) {
					size_t lastSlash = component.FilePath.find_last_of("/\\");
					fileLabel = (lastSlash == std::string::npos) ? component.FilePath : component.FilePath.substr(lastSlash + 1);
				}

				ImGui::Text("Clip: %s", fileLabel.c_str());
				if (!component.FilePath.empty() && ImGui::IsItemHovered()) {
					ImGui::SetTooltip("%s", component.FilePath.c_str());
				}

				if (ImGui::Button("Load Audio...")) {
					std::string path = FileDialogs::OpenFile("AudioClip (*.wav)\0*.wav\0");
					if (!path.empty()) {
						if (component.ActiveHandle != 0) {
							AudioEngine::Stop(component.ActiveHandle);
							component.ActiveHandle = 0;
						}

						component.WasPlaying = false;
						component.Settings.Play = false;
						component.Settings.Paused = false;
						component.FilePath = path;
						component.Clip = CreateReference<AudioClip>(path);
					}
				}

				ImGui::Separator();

				ImGui::DragFloat("Volume", &component.Settings.Volume, 0.01f, 0.0f, 1.0f, "%.2f");
				ImGui::DragFloat("Pan", &component.Settings.Pan, 0.01f, -1.0f, 1.0f, "%.2f");
				ImGui::DragFloat("Speed", &component.Settings.RelativePlaySpeed, 0.01f, 0.01f, 5.0f, "%.2f");

				if (ImGui::Checkbox("Loop", &component.Settings.Loop)) {
					if (component.ActiveHandle != 0) {
						AudioEngine::SetLooping(component.ActiveHandle, component.Settings.Loop);
					}
				}

				ImGui::Separator();

				bool hasValidClip = component.Clip && component.Clip->IsValid();
				if (!hasValidClip) {
					ImGui::BeginDisabled();
				}

				if (!component.Settings.Play) {
					if (ImGui::Button("Play", ImVec2(80, 0))) {
						component.Settings.Play = true;
						component.Settings.Paused = false;
					}
				}
				else {
					if (ImGui::Button("Stop", ImVec2(80, 0))) {
						component.Settings.Play = false;
						component.Settings.Paused = false;
					}

					ImGui::SameLine();

					if (ImGui::Button(component.Settings.Paused ? "Resume" : "Pause", ImVec2(80, 0))) {
						component.Settings.Paused = !component.Settings.Paused;
						if (component.ActiveHandle != 0) {
							AudioEngine::SetPaused(component.ActiveHandle, component.Settings.Paused);
						}
					}
				}

				if (!hasValidClip) {
					ImGui::EndDisabled();
				}
				});


		DrawComponent<CameraComponent>("Camera", entity, [this, entity](auto& component) {
			const char* projectionType[] = { "Orthographic", "Perspective" };
			const char* currentProjection = projectionType[(int)component.Camera.GetProjectionType()];
			if (ImGui::BeginCombo("Projection", currentProjection)) {
				for (int i = 0; i < 2; i++) {
					bool selectedProjection = currentProjection == projectionType[i];
					if (ImGui::Selectable(projectionType[i], selectedProjection)) {
						currentProjection = projectionType[i];
						component.Camera.SetProjectionType((SceneCamera::ProjectionType)i);
					}
					if (selectedProjection) {
						ImGui::SetItemDefaultFocus();
					}
				}

				ImGui::EndCombo();
			}

			if (component.Camera.GetProjectionType() == SceneCamera::ProjectionType::Orthographic) {
				float orthographicSize = component.Camera.GetOrthographicSize();
				if (ImGui::DragFloat("Size", &orthographicSize, 0.1f, 0.01f, 10000.0f)) {
					component.Camera.SetOrthographicSize(orthographicSize);
				}
				float orthographicFar = component.Camera.GetOrthographicFarClip();
				if (ImGui::DragFloat("Far", &orthographicFar, 1.0f, component.Camera.GetOrthographicNearClip() + 0.01f, 100000.0f)) {
					component.Camera.SetOrthographicFarClip(orthographicFar);
				}
				float orthographicNear = component.Camera.GetOrthographicNearClip();
				if (ImGui::DragFloat("Near", &orthographicNear, 0.01f, -100000.0f, orthographicFar - 0.01f)) {
					component.Camera.SetOrthographicNearClip(orthographicNear);
				}
			}

			if (component.Camera.GetProjectionType() == SceneCamera::ProjectionType::Perspective) {
				float perspectiveFOVDegrees = glm::degrees(component.Camera.GetPerspectiveFOV());
				if (ImGui::DragFloat("FOV", &perspectiveFOVDegrees, 0.5f, 1.0f, 179.0f)) {
					component.Camera.SetPerspectiveFOV(glm::radians(perspectiveFOVDegrees));
				}
				float perspectiveFar = component.Camera.GetPerspectiveFar();
				if (ImGui::DragFloat("Far", &perspectiveFar, 1.0f, component.Camera.GetPerspectiveNear() + 0.01f, 100000.0f)) {
					component.Camera.SetPerspectiveFar(perspectiveFar);
				}
				float perspectiveNear = component.Camera.GetPerspectiveNear();
				if (ImGui::DragFloat("Near", &perspectiveNear, 0.01f, 0.01f, perspectiveFar - 0.01f)) {
					component.Camera.SetPerspectiveNear(perspectiveNear);
				}
			}
			if (ImGui::Checkbox("Primary Camera", &component.Primary)) {
				if (component.Primary) {
					auto view = m_Scene->m_Registry.view<CameraComponent>();
					for (auto entt : view)
					{
						if (entt != entity)
						{
							auto& otherCamera = view.get<CameraComponent>(entt);
							otherCamera.Primary = false;
						}
					}
				}
			}
			});
	}

	void SceneHierarchyUnit::DrawAnimatedModelWindow()
	{
		if (!m_Selected || !m_Selected.HasComponent<AnimatedModelComponent>())
		{
			return;
		}

		auto& component = m_Selected.GetComponent<AnimatedModelComponent>();
		auto model = component.ModelAsset;

		if (!model)
		{
			return;
		}

		ImGui::Begin("Animation Settings", nullptr, ImGuiWindowFlags_NoFocusOnAppearing);

		uint32_t animationCount = model->GetAnimationCount();
		ImGui::Text("Animations: %u", animationCount);
		ImGui::Separator();

		static char searchBuffer[128] = "";
		ImGui::InputTextWithHint("##AnimatedModelSearch", "Search by name or index...", searchBuffer, sizeof(searchBuffer));

		std::string searchText(searchBuffer);
		std::string searchTextLower = ToLowerCopy(searchText);

		bool searchIsNumeric = !searchText.empty();
		for (char character : searchText)
		{
			if (!std::isdigit(static_cast<unsigned char>(character)))
			{
				searchIsNumeric = false;
				break;
			}
		}

		uint32_t searchIndex = 0;
		if (searchIsNumeric)
		{
			searchIndex = static_cast<uint32_t>(std::stoul(searchText));
		}

		ImGui::BeginChild("##AnimatedModelList", ImVec2(0.0f, 220.0f), true);

		for (uint32_t i = 0; i < animationCount; ++i)
		{
			std::string animationName = model->GetAnimationName(i);
			std::string animationNameLower = ToLowerCopy(animationName);

			bool matchesSearch = searchText.empty();

			if (!matchesSearch && searchIsNumeric)
			{
				matchesSearch = (i == searchIndex);
			}

			if (!matchesSearch)
			{
				matchesSearch = animationNameLower.find(searchTextLower) != std::string::npos;
			}

			if (!matchesSearch)
			{
				continue;
			}

			bool isCurrent = (i == model->GetCurrentAnimationIndex());
			std::string displayLabel = "[" + std::to_string(i) + "] " + (animationName.empty() ? "(unnamed)" : animationName);

			if (ImGui::Selectable(displayLabel.c_str(), isCurrent))
			{
				model->SetAnimation(i);
			}
		}

		ImGui::EndChild();

		ImGui::Separator();

		float speed = model->GetAnimationSpeed();
		if (ImGui::DragFloat("Speed", &speed, 0.01f, 0.0f, 10.0f))
		{
			model->SetAnimationSpeed(speed);
		}

		if (ImGui::Button(model->IsPaused() ? "Resume" : "Pause"))
		{
			model->TogglePause();
		}

		ImGui::Separator();
		ImGui::Text("Animation Blending");

		if (animationCount == 0) {
			ImGui::TextDisabled("(model has no animations)");
			return;
		}

		auto drawAnimationCombo = [&model, animationCount](const char* label, int& index) {
			index = glm::clamp(index, 0, (int)animationCount - 1);

			std::string currentName = "[" + std::to_string(index) + "] " + model->GetAnimationName(index);
			if (ImGui::BeginCombo(label, currentName.c_str())) {
				for (int i = 0; i < animationCount; i++) {
					std::string itemName = "[" + std::to_string(i) + "] " + model->GetAnimationName(i);
					bool selected = (index == i);
					if (ImGui::Selectable(itemName.c_str(), selected)) {
						index = i;
					}
					if (selected) {
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			};

		bool manualBlend = component.ManualBlend;
		if (ImGui::Checkbox("Manual Blend", &manualBlend)) {
			if (manualBlend) {
				int current = (int)model->GetCurrentAnimationIndex();
				component.BlendFrom = current;
				component.BlendTo = glm::min(current + 1, (int)animationCount - 1);
				component.BlendFactor = 0.0f;
				component.TargetAnimation = -1;
			}
			else {
				component.TargetAnimation = (component.BlendFactor >= 0.5f) ? component.BlendTo : component.BlendFrom;
			}
			component.ManualBlend = manualBlend;
		}

		if (component.ManualBlend) {
			drawAnimationCombo("From", component.BlendFrom);
			drawAnimationCombo("To", component.BlendTo);
			ImGui::SliderFloat("Blend Factor", &component.BlendFactor, 0.0f, 1.0f, "%.2f");
		}
		else {
			int currentAnimation = (int)model->GetCurrentAnimationIndex();
			int selectedAnimation = currentAnimation;
			drawAnimationCombo("Crossfade To", selectedAnimation);
			if (selectedAnimation != currentAnimation) {
				component.TargetAnimation = selectedAnimation;
			}

			ImGui::DragFloat("Fade Duration", &component.CrossFadeDuration, 0.01f, 0.0f, 5.0f, "%.2f");

			if (model->IsBlending()) {
				ImGui::TextDisabled("(blending...)");
			}
		}

		ImGui::End();
	}

	void SceneHierarchyUnit::DrawOptionsMenu()
	{
		if (ImGui::BeginMenu("Options"))
		{
			if (ImGui::MenuItem("Settings", nullptr, m_ShowSettingsWindow))
			{
				m_ShowSettingsWindow = !m_ShowSettingsWindow;
			}

			if (ImGui::MenuItem("Info", nullptr, m_ShowInfoWindow))
			{
				m_ShowInfoWindow = !m_ShowInfoWindow;
			}

			if (ImGui::BeginMenu("Theme"))
			{
				if (ImGui::MenuItem("Dark"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Dark);
				}

				if (ImGui::MenuItem("Light"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Light);
				}

				if (ImGui::MenuItem("Classic"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Classic);
				}

				if (ImGui::MenuItem("Blue"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Blue);
				}

				if (ImGui::MenuItem("Red"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Red);
				}

				if (ImGui::MenuItem("Cyan"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Cyan);
				}

				if (ImGui::MenuItem("Magenta"))
				{
					Monsi::Application::Get().GetImGuiLayer()->SetTheme(Monsi::ImGuiTheme::Magenta);
				}

				ImGui::EndMenu();
			}

			ImGui::EndMenu();
		}
	}

	void SceneHierarchyUnit::DrawInfoWindow()
	{
		if (!m_ShowInfoWindow)
		{
			return;
		}

		ImGui::Begin("Info", &m_ShowInfoWindow);

		ImGui::Text("Renderer3D stats:");
		ImGui::Text("FPS: %.1f", m_FPS);
		ImGui::Text("Frame Time: %.3f ms", (1.0f / m_FPS) * 1000.0f);

		ImGui::Separator();

		Monsi::Renderer3DStatsPerPass stats = Monsi::Renderer3D::GetStats();
		ImGui::Text("Draw Calls per pass: %u", stats.GetTotalDrawCalls());
		ImGui::Text("  Model: %u", stats.ModelDrawCalls);
		ImGui::Text("  Animated Model: %u", stats.AnimatedModelDrawCalls);
		ImGui::Text("  Shadow Map: %u", stats.ShadowDrawCalls);
		ImGui::Text("  Skybox: %u", stats.SkyboxDrawCalls);
		ImGui::Text("Model Instances: %u", stats.ModelInstances + stats.AnimatedModelInstances);
		ImGui::Text("Triangles: %u", stats.GetTotalTriangles());
		ImGui::Separator();
		ImGui::Text("Draw Calls total: %u", stats.GetTotalDrawCalls());
		ImGui::Text("Draw Triangles total: %u", stats.GetTotalTriangles());

		ImGui::End();
	}

	void SceneHierarchyUnit::DrawSettingsWindow()
	{
		if (!m_ShowSettingsWindow)
		{
			return;
		}

		ImGui::Begin("Settings", &m_ShowSettingsWindow);

		static bool vsync = Monsi::Application::Get().GetWindow().IsVSync();

		if (ImGui::Checkbox("VSync", &vsync))
		{
			Monsi::Application::Get().GetWindow().SetVSync(vsync);
		}

		ImGui::End();
	}


	void SceneHierarchyUnit::SetGizmoType(int type)
	{
		m_GizmoType = type;
	}

	void SceneHierarchyUnit::DrawGizmo(float x, float y, float width, float height)
	{
		if (!m_Scene || !m_Selected || m_GizmoType < 0 || !m_Selected.HasComponent<TransformComponent>())
			return;

		Entity cameraEntity = m_Scene->GetPrimaryCameraEntity();
		if (!cameraEntity || !cameraEntity.HasComponent<CameraComponent>())
			return;

		const auto& camera = cameraEntity.GetComponent<CameraComponent>().Camera;
		const glm::mat4& cameraProjection = camera.GetProjectionMatrix();
		glm::mat4 cameraView = glm::inverse(m_Scene->GetWorldTransform(cameraEntity));

		ImGuizmo::SetOrthographic(camera.GetProjectionType() == SceneCamera::ProjectionType::Orthographic);
		ImGuizmo::SetDrawlist();
		ImGuizmo::SetRect(x, y, width, height);

		auto& tc = m_Selected.GetComponent<TransformComponent>();
		glm::mat4 worldTransform = m_Scene->GetWorldTransform(m_Selected);

		bool snap = Input::KeyPressed(MONSI_KEY_LEFT_CONTROL);
		float snapValue = (m_GizmoType == ImGuizmo::OPERATION::ROTATE) ? 45.0f : 0.5f;
		float snapValues[3] = { snapValue, snapValue, snapValue };

		ImGuizmo::Manipulate(glm::value_ptr(cameraView), glm::value_ptr(cameraProjection),
			(ImGuizmo::OPERATION)m_GizmoType, ImGuizmo::MODE::LOCAL,
			glm::value_ptr(worldTransform), nullptr, snap ? snapValues : nullptr);

		if (ImGuizmo::IsUsing())
		{
			glm::mat4 localTransform = glm::inverse(m_Scene->GetParentWorldTransform(m_Selected)) * worldTransform;

			glm::vec3 translation, rotation, scale;
			Math::DecomposeTransform(localTransform, translation, rotation, scale);

			tc.Translation = translation;
			tc.Rotation = glm::quat(rotation);
			tc.Scale = scale;
		}
	}
}