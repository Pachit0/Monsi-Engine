#pragma once

#include <vector>
#include <string>
#include <unordered_map>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "Mesh.h"
#include "Texture.h"
#include "ModelImportSettings.h"

namespace Monsi {

	struct RawMeshData {
		std::vector<StaticVertex> Vertices;
		std::vector<unsigned int> Indices;
		Math::AABB Bounds;

		glm::vec4 DiffuseColor{ 1.0f };
		glm::vec3 SpecularColor{ 1.0f };
		float Shininess = 32.0f;
		bool DoubleSided = false;

		std::string DiffuseTexPath;
		std::string SpecularTexPath;
		std::string NormalTexPath;
	};

	struct LoadedModelCpuData {
		bool Success = false;
		std::string FilePath;
		std::string Directory;
		ModelImportSettings Settings;
		std::vector<RawMeshData> Meshes;
	};

	class StaticModel {
	public:
		StaticModel() = default;
		explicit StaticModel(const std::string& filepath);
		StaticModel(const std::string& filepath, const ModelImportSettings& settings);
		StaticModel(const std::string& filepath, const ModelImportSettings& settings, LoadedModelCpuData&& preParsedData);

		void LoadModel(const std::string& filepath);
		void LoadModel(const std::string& filepath, const ModelImportSettings& settings);

		static LoadedModelCpuData ParseModelCpu(const std::string& filepath, const ModelImportSettings& settings);
		void UploadToGpu(LoadedModelCpuData&& cpuData);

		const std::string& GetFilePath() const { return m_FilePath; }
		const ModelImportSettings& GetModelSettings() const { return m_ModelSettings; }
		const std::vector<StaticMesh>& GetMeshes() const { return m_Meshes; }

	private:
		void processNode(aiNode* node, const aiScene* scene);
		StaticMesh processMesh(aiMesh* mesh, const aiScene* scene);
		Reference<Texture2D> loadMaterialTexture(aiMaterial* mat, aiTextureType type);

	private:
		std::string m_FilePath;
		std::string m_Directory;
		ModelImportSettings m_ModelSettings;
		std::vector<StaticMesh> m_Meshes;
		std::unordered_map<std::string, Reference<Texture2D>> m_TextureCache;
	};

}