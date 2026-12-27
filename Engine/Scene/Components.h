#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "SceneCamera.h"
#include "SkyBoxPass.h"
#include "ShadowMap.h"
#include "Mesh.h"
#include "StaticModel.h"
#include "AnimatedModel.h"
#include "ScriptableEntity.h"
#include "AudioClip.h"
#include "AudioEngine.h"
#include "SSAO.h"
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

namespace Monsi {

	struct StaticMeshComponent {
		Reference<StaticMesh> MeshAsset;

		StaticMeshComponent() = default;
		StaticMeshComponent(const StaticMeshComponent& other) = default;
		StaticMeshComponent(const Reference<StaticMesh>& mesh) : MeshAsset(mesh) {}
	};

	struct StaticModelComponent {
		Reference<StaticModel> ModelAsset;
		ModelImportSettings Settings;

		StaticModelComponent() = default;
		StaticModelComponent(const StaticModelComponent& other) = default;
		StaticModelComponent(const Reference<StaticModel>& model) : ModelAsset(model) {}
	};

	struct AnimatedModelComponent {
		Reference<AnimatedModel> ModelAsset;
		ModelImportSettings Settings;

		int TargetAnimation = -1;
		float CrossFadeDuration = 0.25f;

		bool ManualBlend = false;
		int BlendFrom = 0;
		int BlendTo = 0;
		float BlendFactor = 0.0f;

		AnimatedModelComponent() = default;
		AnimatedModelComponent(const AnimatedModelComponent& other) = default;
		AnimatedModelComponent(const Reference<AnimatedModel>& model) : ModelAsset(model) {}
	};

	struct SkyBoxComponent {
		Reference<CubeMapTexture> SkyboxTexture;
		std::array<std::string, 6> FilePath;
		std::string SingleFilePath;

		SkyBoxComponent() = default;
		SkyBoxComponent(const SkyBoxComponent& other) = default;
		SkyBoxComponent(const Reference<CubeMapTexture>& texture, const std::string& path) : SkyboxTexture(texture), SingleFilePath(path) {}
		SkyBoxComponent(const Reference<CubeMapTexture>& texture, const std::array<std::string, 6>& paths) : SkyboxTexture(texture), FilePath(paths) {}
	};

	struct ShadowMapComponent {
		Reference<ShadowMap> Shadow;
		ShadowMapSettings Settings;

		ShadowMapComponent() = default;
		ShadowMapComponent(const ShadowMapComponent& other) = default;
		ShadowMapComponent(const Reference<ShadowMap>& shadow) : Shadow(shadow) {}
	};

	struct DirectionalLightComponent {
		glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
		glm::vec3 Direction = { 0.0f, -1.0f, 0.0f };
		float Intensity = 1.0f;

		DirectionalLightComponent() = default;
		DirectionalLightComponent(const DirectionalLightComponent& other) = default;
	};

	struct PointLightComponent {
		glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
		float Intensity = 1.0f;
		float Radius = 10.0f;

		PointLightComponent() = default;
		PointLightComponent(const PointLightComponent& other) = default;
	};

	struct TransformComponent {
		glm::vec3 Translation = glm::vec3{ 0.0f, 0.0f, 0.0f };
		glm::quat Rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
		glm::vec3 Scale = glm::vec3{ 1.0f, 1.0f, 1.0f };

		TransformComponent() = default;
		TransformComponent(const TransformComponent& other) = default;
		TransformComponent(const glm::vec3& translation) : Translation(translation) {}

		glm::mat4 GetTransform() const {
			return glm::translate(glm::mat4(1.0f), Translation)
				* glm::mat4_cast(Rotation)
				* glm::scale(glm::mat4(1.0f), Scale);
		}
	};

	struct SpriteRendererComponent {
		glm::vec4 Color = glm::vec4({ 1.0f,1.0f,1.0f,1.0f });

		SpriteRendererComponent() = default;
		SpriteRendererComponent(const SpriteRendererComponent& other) = default;
		SpriteRendererComponent(const glm::vec4& color) : Color(color) {}
	};

	struct TagComponent {
		std::string Tag;

		TagComponent() = default;
		TagComponent(const TagComponent& other) = default;
		TagComponent(const std::string& tag) : Tag(tag) {}
	};

	struct CameraComponent {
		SceneCamera Camera;
		bool Primary = true;
		bool FixedAspectRatio = false;

		CameraComponent() = default;
		CameraComponent(const CameraComponent& other) = default;
	};

	struct SSAOComponent
	{
		Reference<SSAO> SSAOInstance;
		SSAOSettings Settings;

		SSAOComponent() = default;
		SSAOComponent(const SSAOComponent&) = default;
		SSAOComponent(const Reference<SSAO>& ssao) : SSAOInstance(ssao)
		{
			if (SSAOInstance) {
				Settings = SSAOInstance->GetSettings();
			}
		}

		void ApplySettings()
		{
			if (!SSAOInstance) {
				return;
			}

			const SSAOSettings& live = SSAOInstance->GetSettings();
			if (live.Radius != Settings.Radius ||
				live.Bias != Settings.Bias ||
				live.KernelSize != Settings.KernelSize)
			{
				SSAOInstance->SetSettings(Settings);
			}
		}
	};

	struct AudioClipComponent
	{
		Reference<AudioClip> Clip;
		std::string FilePath;
		AudioClipSettings Settings;

		AudioHandle ActiveHandle = 0;
		bool WasPlaying = false;

		AudioClipComponent() = default;
		AudioClipComponent(const AudioClipComponent&) = default;
		AudioClipComponent(const Reference<AudioClip>& clip, const std::string& path = "") : Clip(clip), FilePath(path) {}
	};


	struct RelationshipComponent
	{
		entt::entity Parent = entt::null;
		std::vector<entt::entity> Children;

		RelationshipComponent() = default;
		RelationshipComponent(const RelationshipComponent&) = default;
	};

	struct NativeScriptComponent
	{
		ScriptableEntity* Instance = nullptr;
		bool Created = false;

		ScriptableEntity* (*InstantiateFuncPtr)() = nullptr;
		void (*DestroyInstanceFuncPtr)(NativeScriptComponent*) = nullptr;

		template<typename T>
		void Bind()
		{
			InstantiateFuncPtr = []() { return static_cast<ScriptableEntity*>(new T()); };
			DestroyInstanceFuncPtr = [](NativeScriptComponent* nativeScript) {
				delete nativeScript->Instance;
				nativeScript->Instance = nullptr;
				nativeScript->Created = false;
				};

			if (!Instance)
				Instance = InstantiateFuncPtr();
		}

		template<typename T>
		T* GetScriptAs()
		{
			return dynamic_cast<T*>(Instance);
		}
	};
}