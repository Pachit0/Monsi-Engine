#pragma once

#include <Monsi.h>
#include "SceneHierarchyUnit.h"


class Sandbox3D : public Monsi::Layer {
public:
	Sandbox3D();
	virtual ~Sandbox3D() = default;

	void OnLayerAttach() override;
	void OnLayerUpdate(Monsi::TimeStep timestep) override;
	void OnLayerDetach() override;
	void OnImGuiDraw() override;
	void OnLayerEvent(Monsi::Event& event) override;
private:
	bool OnKeyPressed(Monsi::KeyEventPressed& event);

	void SceneSaveAs();
	void SceneSave();
	void SceneNew();
	void SceneOpenAs();
	void SceneOpen();
private:
	glm::vec2 m_ViewportSize;
	bool m_ViewportFocused;
	bool m_ViewportHovered;
	int m_GuizmoType = -1;

	Monsi::Reference<Monsi::FrameBuffer> m_FrameBuffer;
	
	Monsi::Reference<Monsi::StaticModel> m_Backpack;
	Monsi::Reference<Monsi::StaticModel> m_Sponza;

	Monsi::Reference<Monsi::AnimatedModel> m_CesiumMan;

	Monsi::Reference<Monsi::CubeMapTexture> m_SkyBoxTest;
	Monsi::Reference<Monsi::SkyBoxPass> m_SkyBoxPass;
	Monsi::Reference<Monsi::ShadowMap> m_ShadowMap;

	Monsi::Reference<Monsi::StaticMesh> m_SphereTest;
	Monsi::Reference<Monsi::StaticMesh> m_CubeTest;
	Monsi::Reference<Monsi::StaticMesh> m_TorusTest;
	Monsi::Reference<Monsi::StaticMesh> m_CylinderTest;
	Monsi::Reference<Monsi::StaticMesh> m_ConeTest;
	Monsi::Reference<Monsi::StaticMesh> m_QuadTest;
	Monsi::Reference<Monsi::Material> m_ShpereMaterial;

	Monsi::Reference<Monsi::Scene> m_Scene;
	Monsi::Entity m_CesiumManEntity;
	Monsi::Entity m_CesiumManVisualEntity;
	Monsi::Entity m_CameraPerspectiveEntity;
	Monsi::Entity m_CameraOrthogonalEntity;
	Monsi::Entity m_SkyBoxEntity;
	Monsi::Entity m_MainLightEntity;
	Monsi::Entity m_PointLightEntity;
	Monsi::Entity m_BackpackEntity;
	Monsi::Entity m_SponzaEntity;
	Monsi::Entity m_Sponza2Entity;
	Monsi::Entity m_SphereEntity;
	Monsi::Entity m_CubeEntity;
	Monsi::Entity m_TorusEntity;
	Monsi::Entity m_ConeEntity;
	Monsi::Entity m_CylinderEntity;
	Monsi::Entity m_QuadEntity;
	Monsi::Entity m_ShadowMapEntity;
	Monsi::Entity m_SSAOEntity;

	Monsi::SceneHierarchyUnit m_Unit;
	glm::vec3 m_SpherePosition;
	//Monsi::Reference<Monsi::AudioClip> m_SoundTest;

private:
	float m_FPS = 0.0f;
	float m_FrameTimeAccumulator = 0.0f;
	int m_FrameCount = 0;
	const float m_UpdateInterval = 0.5f;
};