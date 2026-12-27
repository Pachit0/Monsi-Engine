#pragma once


//	Core
#include "Core/Engine.h"
#include "Core/Logger.h"
#include "Core/Layer.h"
#include "Core/MonsiKeyCodes.h"
#include "Core/MonsiMouseButtonCodes.h"
#include "Core/Input.h"
#include "Core/TimeStep.h"
#include "Core/ColorPalette.h"

//	ImGui
#include "ImGui/ImGuiLayer.h"

// Scene
#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include "Scene/ScriptableEntity.h"
#include "Scene/Components.h"

//  Model & Mesh
#include "Mesh.h"
#include "StaticModel.h"
#include "AnimatedModel.h"
#include "ModelLoader/MeshBuilder.h"

//	Renderer
#include "Renderer/Renderer.h"
#include "Renderer/RenderCommand.h"
#include "Renderer/Buffers.h"
#include "Renderer/Shader.h"
#include "Renderer/VertexArray.h"
#include "Renderer/Texture.h"
#include "Renderer/SubTexture2D.h"
#include "Renderer/OrthographicCamera.h"
#include "Renderer/Renderer2D.h"
#include "Renderer/Renderer3D.h"
#include "Renderer/FrameBuffer.h"
#include "Renderer/Lighting.h"

//	CameraControls
#include "Renderer/OrthographicControl.h"

//  Scripts
#include "Scripts/CameraControllerScript.h"
#include "Scripts/CameraFollowScript.h"
#include "Scripts/PlayerControllerScript.h"

//  Audio
#include "Audio/AudioEngine.h"
#include "Audio/AudioClip.h"