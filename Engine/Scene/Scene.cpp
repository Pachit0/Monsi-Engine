#include "MonsiPch.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glad/glad.h>

#include "Renderer2D.h"
#include "Renderer3D.h"
#include "Scene.h"
#include "Components.h"
#include "Entity.h"
#include "RenderInitializator.h"
#include "ShadowMap.h"
#include "AudioEngine.h"

namespace Monsi {

	Scene::Scene()
	{
	}

	Scene::~Scene()
	{
		m_Registry.view<NativeScriptComponent>().each([](auto, auto& nsc)
			{
				if (nsc.Instance && nsc.DestroyInstanceFuncPtr)
					nsc.DestroyInstanceFuncPtr(&nsc);
			});
	}

	Entity Scene::CreateEntity(const std::string& name, bool hasTransform)
	{
		Entity e{ m_Registry.create(), this };

		if (hasTransform)
			e.AddComponent<TransformComponent>();

		auto& tag = e.AddComponent<TagComponent>();
		tag.Tag = name.empty() ? "Entity" : name;

		return e;
	}

	Entity Scene::CreateEntityEmpty()
	{
		Entity e{ m_Registry.create(), this };

		auto& tag = e.AddComponent<TagComponent>();
		tag.Tag = "Empty Entity";

		return e;
	}

	void Scene::RemoveEntity(Entity entity)
	{
		entt::entity handle = entity;

		if (!m_Registry.valid(handle))
			return;

		if (m_Registry.all_of<RelationshipComponent>(handle))
		{
			auto children = m_Registry.get<RelationshipComponent>(handle).Children;
			for (auto child : children)
				RemoveEntity(Entity{ child, this });
		}

		entity.RemoveParent();
		m_Registry.destroy(handle);
	}

	glm::mat4 Scene::GetWorldTransform(entt::entity entity)
	{
		glm::mat4 local(1.0f);
		if (m_Registry.all_of<TransformComponent>(entity))
			local = m_Registry.get<TransformComponent>(entity).GetTransform();

		if (m_Registry.all_of<RelationshipComponent>(entity))
		{
			entt::entity parent = m_Registry.get<RelationshipComponent>(entity).Parent;
			if (parent != entt::null && m_Registry.valid(parent))
				return GetWorldTransform(parent) * local;
		}

		return local;
	}

	glm::mat4 Scene::GetWorldTransform(Entity entity)
	{
		return GetWorldTransform((entt::entity)entity);
	}

	glm::mat4 Scene::GetParentWorldTransform(Entity entity)
	{
		entt::entity handle = entity;

		if (m_Registry.all_of<RelationshipComponent>(handle))
		{
			entt::entity parent = m_Registry.get<RelationshipComponent>(handle).Parent;
			if (parent != entt::null && m_Registry.valid(parent))
				return GetWorldTransform(parent);
		}

		return glm::mat4(1.0f);
	}

	void Scene::EnsureGBuffer(uint32_t width, uint32_t height)
	{
		if (width == 0 || height == 0) return;

		if (!m_GBuffer)
		{
			FrameBufferSpec spec;
			spec.Width = width;
			spec.Height = height;
			spec.Attachments = { FrameBufferTextureFormat::RGBA16F, FrameBufferTextureFormat::RGBA16F };

			m_GBuffer = FrameBuffer::Create(spec);
		}
		else
		{
			m_GBuffer->Resize(width, height);
		}
	}

	void Scene::OnUpdate(TimeStep timeStep)
	{
		SceneCamera* mainCamera = nullptr;
		glm::mat4 cameraTransform;
		glm::vec3 cameraPosition;

		RenderTypeEnum renderType = RenderSystem::GetActiveType();

		{
			m_Registry.view<NativeScriptComponent>().each([=](auto entity, auto& nativeScript)
				{
					if (!nativeScript.Instance)
					{
						if (!nativeScript.InstantiateFuncPtr) return;
						nativeScript.Instance = nativeScript.InstantiateFuncPtr();
					}

					if (!nativeScript.Created)
					{
						nativeScript.Instance->m_Entity = Entity{ entity, this };
						nativeScript.Instance->OnCreate();
						nativeScript.Created = true;
					}

					nativeScript.Instance->OnUpdate(timeStep);
				});
		}

		auto view = m_Registry.view<TransformComponent, CameraComponent>();
		for (auto entity : view)
		{
			auto& camera = view.get<CameraComponent>(entity);
			if (camera.Primary)
			{
				mainCamera = &camera.Camera;
				cameraTransform = GetWorldTransform(entity);
				cameraPosition = glm::vec3(cameraTransform[3]);
				break;
			}
		}

		auto audioView = m_Registry.view<AudioClipComponent>();
		for (auto entity : audioView)
		{
			auto& comp = audioView.get<AudioClipComponent>(entity);
			if (!comp.Clip) continue;

			if (comp.Settings.Play && !comp.WasPlaying)
			{
				comp.ActiveHandle = AudioEngine::PlaySound2D(
					comp.Clip,
					comp.Settings.Volume,
					comp.Settings.Pan,
					comp.Settings.RelativePlaySpeed,
					comp.Settings.Loop
				);
				comp.WasPlaying = true;
			} else if (!comp.Settings.Play && comp.WasPlaying)
			{
				AudioEngine::Stop(comp.ActiveHandle);
				comp.ActiveHandle = 0;
				comp.WasPlaying = false;
			}

			if (comp.WasPlaying)
			{
				if (!AudioEngine::IsPlaying(comp.ActiveHandle))
				{
					comp.Settings.Play = false;
					comp.Settings.Paused = false;
					comp.WasPlaying = false;
					comp.ActiveHandle = 0;
				}
				else
				{
					AudioEngine::SetPaused(comp.ActiveHandle, comp.Settings.Paused);
					AudioEngine::SetVolume(comp.ActiveHandle, comp.Settings.Volume);
					AudioEngine::SetPan(comp.ActiveHandle, comp.Settings.Pan);
					AudioEngine::SetRelativePlaySpeed(comp.ActiveHandle, comp.Settings.RelativePlaySpeed);
					AudioEngine::SetLooping(comp.ActiveHandle, comp.Settings.Loop);
				}
			}
		}


		if (!mainCamera) return;

		if (renderType == RenderTypeEnum::Renderer3D)
		{
			Renderer3D::ResetStats();

			glm::vec3 cameraPos = cameraPosition;
			glm::mat4 viewMatrix = glm::inverse(cameraTransform);
			glm::mat4 viewProj = mainCamera->GetProjectionMatrix() * viewMatrix;



			SceneLighting sceneLighting;
			auto DirectionalLightView = m_Registry.view<DirectionalLightComponent>();
			for (auto entity : DirectionalLightView)
			{
				auto& light = DirectionalLightView.get<DirectionalLightComponent>(entity);
				sceneLighting.MainLight.Direction = light.Direction;
				sceneLighting.MainLight.Color = light.Color;
				sceneLighting.MainLight.Intensity = light.Intensity;
			}

			auto PointLightView = m_Registry.view<TransformComponent, PointLightComponent>();
			for (auto entity : PointLightView)
			{
				auto& light = PointLightView.get<PointLightComponent>(entity);
				glm::vec3 position = glm::vec3(GetWorldTransform(entity)[3]);
				sceneLighting.PointLights.push_back({ position, light.Color, light.Intensity, light.Radius });
			}

			Renderer3D::SetSceneLighting(sceneLighting);

			auto skyboxView = m_Registry.view<SkyBoxComponent>();
			for (auto entity : skyboxView)
			{
				auto& skybox = skyboxView.get<SkyBoxComponent>(entity);
				if (skybox.SkyboxTexture)
				{
					glm::mat4 skyboxViewMatrix = glm::mat4(glm::mat3(viewMatrix));

					glm::mat4 projMatrix;
					if (mainCamera->GetProjectionType() == SceneCamera::ProjectionType::Orthographic)
					{
						float aspectRatio = (m_ViewportHeight > 0) ? (float)m_ViewportWidth / (float)m_ViewportHeight : 1.0f;
						projMatrix = glm::perspective(glm::radians(45.0f), aspectRatio, 0.1f, 100.0f);
					}
					else
					{
						projMatrix = mainCamera->GetProjectionMatrix();
					}

					Renderer3D::DrawSkyBox(skyboxViewMatrix, projMatrix, skybox.SkyboxTexture);
				}
			}

			auto ssaoView = m_Registry.view<SSAOComponent>();
			if (!ssaoView.empty())
			{
				EnsureGBuffer(m_ViewportWidth, m_ViewportHeight);

				if (m_GBuffer)
				{
					Renderer3D::BeginGBuffer(viewMatrix, mainCamera->GetProjectionMatrix(), m_GBuffer);

					auto gbufferMeshGroup = m_Registry.view<TransformComponent, StaticMeshComponent>();
					for (auto entity : gbufferMeshGroup)
					{
						auto& mesh = gbufferMeshGroup.get<StaticMeshComponent>(entity);
						Renderer3D::DrawMeshToGBuffer(mesh.MeshAsset.get(), GetWorldTransform(entity));
					}

					auto gbufferModelGroup = m_Registry.view<TransformComponent, StaticModelComponent>();
					for (auto entity : gbufferModelGroup)
					{
						auto& model = gbufferModelGroup.get<StaticModelComponent>(entity);
						Renderer3D::DrawModelToGBuffer(model.ModelAsset, GetWorldTransform(entity));
					}

					Renderer3D::EndGBuffer();
				}

				for (auto entity : ssaoView)
				{
					auto& ssaoComp = ssaoView.get<SSAOComponent>(entity);
					if (ssaoComp.SSAOInstance && m_GBuffer)
					{
						if (m_ViewportWidth != ssaoComp.Settings.Width || m_ViewportHeight != ssaoComp.Settings.Height)
						{
							ssaoComp.Settings.Width = m_ViewportWidth;
							ssaoComp.Settings.Height = m_ViewportHeight;
							Renderer3D::ResizeSSAO(m_ViewportWidth, m_ViewportHeight, ssaoComp.SSAOInstance);
						}

						ssaoComp.ApplySettings();
						Renderer3D::DrawSSAO(ssaoComp.SSAOInstance, m_GBuffer, mainCamera->GetProjectionMatrix());
					}
				}
			}

			Renderer3D::Begin3D(viewProj, cameraPos);

			auto staticMeshGroup = m_Registry.view<TransformComponent, StaticMeshComponent>();
			for (auto entity : staticMeshGroup)
			{
				auto& mesh = staticMeshGroup.get<StaticMeshComponent>(entity);
				Renderer3D::DrawMesh(mesh.MeshAsset.get(), GetWorldTransform(entity), glm::vec4(1.0f));
			}

			auto staticModelGroup = m_Registry.view<TransformComponent, StaticModelComponent>();
			for (auto entity : staticModelGroup)
			{
				auto& model = staticModelGroup.get<StaticModelComponent>(entity);
				Renderer3D::DrawModel(model.ModelAsset, GetWorldTransform(entity), glm::vec4(1.0f));
			}

			auto animatedModelGroup = m_Registry.view<TransformComponent, AnimatedModelComponent>();
			for (auto entity : animatedModelGroup)
			{
				auto& model = animatedModelGroup.get<AnimatedModelComponent>(entity);
				if (!model.ModelAsset) continue;

				if (model.ManualBlend)
				{
					model.ModelAsset->SetBlend(
						static_cast<uint32_t>(model.BlendFrom),
						static_cast<uint32_t>(model.BlendTo),
						model.BlendFactor);
				}
				else if (model.TargetAnimation >= 0)
				{
					model.ModelAsset->CrossFadeTo(
						static_cast<uint32_t>(model.TargetAnimation),
						model.CrossFadeDuration);
					model.TargetAnimation = -1;
				}

				model.ModelAsset->UpdateAnimation(timeStep);
				Renderer3D::DrawAnimatedModel(model.ModelAsset, GetWorldTransform(entity), glm::vec4(1.0f));
			}

			bool hasShadowMap = false;

			auto shadowMapView = m_Registry.view<ShadowMapComponent>();
			for (auto entity : shadowMapView) {
				auto& shadowMapComp = shadowMapView.get<ShadowMapComponent>(entity);
				if (shadowMapComp.Shadow) {
					hasShadowMap = true;

					const auto& settings = shadowMapComp.Settings;

					if (m_ShadowMapFramebufferWidth != shadowMapComp.Settings.Width || m_ShadowMapFramebufferHeight != shadowMapComp.Settings.Height) {
						m_ShadowMapFramebufferHeight = shadowMapComp.Settings.Height;
						m_ShadowMapFramebufferWidth = shadowMapComp.Settings.Width;

						Renderer3D::ResizeShadowMap(settings.Width, settings.Height, shadowMapComp.Shadow);
					}

					glm::vec3 lightPos = cameraPosition - sceneLighting.MainLight.Direction * settings.LightDistance;

					glm::vec3 lightDir = glm::normalize(sceneLighting.MainLight.Direction);
					glm::vec3 upVector = glm::vec3(0.0f, 1.0f, 0.0f);

					if (std::abs(lightDir.y) > 0.999f) {
						upVector = glm::vec3(0.0f, 0.0f, 1.0f);
					}

					glm::mat4 lightView = glm::lookAt(lightPos, cameraPosition, upVector);
					glm::mat4 lightProjection = glm::ortho(-settings.OrthoSize, settings.OrthoSize, -settings.OrthoSize, settings.OrthoSize, settings.NearPlane, settings.FarPlane);
					glm::mat4 lightSpaceMatrix = lightProjection * lightView;

					Renderer3D::DrawShadowMap(lightView, lightProjection, shadowMapComp.Shadow);
					Renderer3D::SetShadowMapData(lightSpaceMatrix, shadowMapComp.Shadow, shadowMapComp.Settings.ShadowIntensity);
				}
			}

			if (!hasShadowMap) {
				Renderer3D::SetShadowMapData(glm::mat4(1.0f), nullptr, 0.0f);
			}

			Renderer3D::End3D();
		}
		else
		{
			Renderer2D::BeginScene2D(mainCamera->GetProjectionMatrix(), cameraTransform);

			auto spriteGroup = m_Registry.group<TransformComponent>(entt::get<SpriteRendererComponent>);
			for (auto entity : spriteGroup)
			{
				auto& sprite = spriteGroup.get<SpriteRendererComponent>(entity);
				Renderer2D::drawQuad(GetWorldTransform(entity), sprite.Color);
			}

			Renderer2D::EndScene2D();
		}
	}

	void Scene::OnViewportResize(uint32_t width, uint32_t height)
	{
		m_ViewportWidth = width;
		m_ViewportHeight = height;

		if (m_GBuffer)
			m_GBuffer->Resize(width, height);

		auto view = m_Registry.view<TransformComponent, CameraComponent>();
		for (auto entity : view) {
			auto& cameraComponent = view.get<CameraComponent>(entity);
			if (!cameraComponent.FixedAspectRatio) {
				cameraComponent.Camera.SetViewportSize(width, height);
			}
		}
	}

	Monsi::Entity Scene::GetPrimaryCameraEntity()
	{
		auto view = m_Registry.view<CameraComponent>();
		for (auto entity : view)
		{
			auto& camera = view.get<CameraComponent>(entity);
			if (camera.Primary) {
				return Entity{ entity, this };
			}
		}
		return { entt::null, this };
	}

	template<typename T>
	void Scene::OnAddComponent(Entity entity, T& component) {
		static_assert(false);
	}

	template<>
	void Scene::OnAddComponent<TagComponent>(Entity entity, TagComponent& component) {}

	template<>
	void Scene::OnAddComponent<TransformComponent>(Entity entity, TransformComponent& component) {}

	template<>
	void Scene::OnAddComponent<SpriteRendererComponent>(Entity entity, SpriteRendererComponent& component) {}

	template<>
	void Scene::OnAddComponent<CameraComponent>(Entity entity, CameraComponent& component)
	{
		if (m_ViewportWidth > 0 && m_ViewportHeight > 0) {
			component.Camera.SetViewportSize(m_ViewportWidth, m_ViewportHeight);
		}
	}

	template<>
	void Scene::OnAddComponent<DirectionalLightComponent>(Entity entity, DirectionalLightComponent& component) {}

	template<>
	void Scene::OnAddComponent<PointLightComponent>(Entity entity, PointLightComponent& component) {}

	template<>
	void Scene::OnAddComponent<StaticMeshComponent>(Entity entity, StaticMeshComponent& component) {}

	template<>
	void Scene::OnAddComponent<StaticModelComponent>(Entity entity, StaticModelComponent& component) {}

	template<>
	void Scene::OnAddComponent<AnimatedModelComponent>(Entity entity, AnimatedModelComponent& component) {}

	template<>
	void Scene::OnAddComponent<SkyBoxComponent>(Entity entity, SkyBoxComponent& component) {}

	template<>
	void Scene::OnAddComponent<AudioClipComponent>(Entity entity, AudioClipComponent& component) {}

	template<>
	void Scene::OnAddComponent<ShadowMapComponent>(Entity entity, ShadowMapComponent& component) {
		m_ShadowMapFramebufferWidth = component.Settings.Width;
		m_ShadowMapFramebufferHeight = component.Settings.Height;
	}

	template<>
	void Scene::OnAddComponent<NativeScriptComponent>(Entity entity, NativeScriptComponent& component) {}

	template<>
	void Scene::OnAddComponent<SSAOComponent>(Entity entity, SSAOComponent& component)
	{
		if (!component.SSAOInstance) {
			component.SSAOInstance = SSAO::Create(component.Settings);
		}

		uint32_t width = (m_ViewportWidth > 0) ? m_ViewportWidth : component.Settings.Width;
		uint32_t height = (m_ViewportHeight > 0) ? m_ViewportHeight : component.Settings.Height;
		EnsureGBuffer(width, height);
	}
}