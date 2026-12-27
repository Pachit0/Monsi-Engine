#include "MonsiPch.h"
#include "StaticModel.h"

namespace Monsi {

	namespace {

		std::string ResolveTexturePath(const std::string& directory, const aiMaterial* mat, aiTextureType type)
		{
			if (!mat || mat->GetTextureCount(type) == 0)
				return {};

			aiString str;
			mat->GetTexture(type, 0, &str);
			if (str.length == 0)
				return {};

			std::string texPath(str.C_Str());
			if (directory.empty())
				return texPath;

			return directory + "/" + texPath;
		}

		void ExtractNodeData(aiNode* node, const aiScene* scene, const std::string& directory, std::vector<RawMeshData>& outMeshes)
		{
			for (uint32_t i = 0; i < node->mNumMeshes; i++)
			{
				aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
				RawMeshData raw;

				raw.Vertices.reserve(mesh->mNumVertices);
				for (uint32_t v = 0; v < mesh->mNumVertices; v++)
				{
					StaticVertex vertex;
					vertex.Position = { mesh->mVertices[v].x, mesh->mVertices[v].y, mesh->mVertices[v].z };
					vertex.Normal = mesh->HasNormals()
						? glm::vec3{ mesh->mNormals[v].x, mesh->mNormals[v].y, mesh->mNormals[v].z }
					: glm::vec3{ 0.0f, 1.0f, 0.0f };
					vertex.TexCoords = mesh->mTextureCoords[0]
						? glm::vec2{ mesh->mTextureCoords[0][v].x, mesh->mTextureCoords[0][v].y }
					: glm::vec2{ 0.0f, 0.0f };
					raw.Vertices.push_back(vertex);
				}

				size_t totalIndices = 0;
				for (uint32_t f = 0; f < mesh->mNumFaces; f++)
					totalIndices += mesh->mFaces[f].mNumIndices;
				raw.Indices.reserve(totalIndices);

				for (uint32_t f = 0; f < mesh->mNumFaces; f++)
				{
					const aiFace& face = mesh->mFaces[f];
					for (uint32_t j = 0; j < face.mNumIndices; j++)
						raw.Indices.push_back(face.mIndices[j]);
				}

				if (mesh->mMaterialIndex >= 0 && scene->HasMaterials())
				{
					aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

					aiColor3D diffuseColor(1.0f, 1.0f, 1.0f);
					if (material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColor) == AI_SUCCESS)
						raw.DiffuseColor = glm::vec4(diffuseColor.r, diffuseColor.g, diffuseColor.b, 1.0f);

					aiColor3D specularColor(1.0f, 1.0f, 1.0f);
					if (material->Get(AI_MATKEY_COLOR_SPECULAR, specularColor) == AI_SUCCESS)
						raw.SpecularColor = glm::vec3(specularColor.r, specularColor.g, specularColor.b);

					float shininess = 32.0f;
					if (material->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS)
						raw.Shininess = shininess;

					int twoSided = 0;
					if (material->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS)
						raw.DoubleSided = (twoSided != 0);

					raw.DiffuseTexPath = ResolveTexturePath(directory, material, aiTextureType_DIFFUSE);
					raw.SpecularTexPath = ResolveTexturePath(directory, material, aiTextureType_SPECULAR);
					raw.NormalTexPath = ResolveTexturePath(directory, material, aiTextureType_HEIGHT);
				}

				raw.Bounds.Min = { mesh->mAABB.mMin.x, mesh->mAABB.mMin.y, mesh->mAABB.mMin.z };
				raw.Bounds.Max = { mesh->mAABB.mMax.x, mesh->mAABB.mMax.y, mesh->mAABB.mMax.z };

				outMeshes.push_back(std::move(raw));
			}

			for (uint32_t i = 0; i < node->mNumChildren; i++)
			{
				ExtractNodeData(node->mChildren[i], scene, directory, outMeshes);
			}
		}

	}

	StaticModel::StaticModel(const std::string& filepath)
	{
		LoadModel(filepath);
	}

	StaticModel::StaticModel(const std::string& filepath, const ModelImportSettings& settings)
	{
		LoadModel(filepath, settings);
	}

	StaticModel::StaticModel(const std::string& filepath, const ModelImportSettings& settings, LoadedModelCpuData&& preParsedData)
	{
		m_FilePath = filepath;
		m_ModelSettings = settings;
		UploadToGpu(std::move(preParsedData));
	}

	void StaticModel::LoadModel(const std::string& filepath)
	{
		LoadModel(filepath, ModelImportSettings{});
	}

	void StaticModel::LoadModel(const std::string& filepath, const ModelImportSettings& settings)
	{
		LoadedModelCpuData cpuData = ParseModelCpu(filepath, settings);
		if (!cpuData.Success)
		{
			ENGINE_ASSERT(false, "StaticModel load failed!");
			return;
		}

		UploadToGpu(std::move(cpuData));
	}

	LoadedModelCpuData StaticModel::ParseModelCpu(const std::string& filepath, const ModelImportSettings& settings)
	{
		LoadedModelCpuData result;
		result.FilePath = filepath;
		result.Settings = settings;

		auto lastSlash = filepath.find_last_of("/\\");
		result.Directory = (lastSlash != std::string::npos) ? filepath.substr(0, lastSlash) : "";

		Assimp::Importer importer;
		unsigned int flags = aiProcess_Triangulate | aiProcess_GenBoundingBoxes;

		if (settings.GenSmoothNormals)     flags |= aiProcess_GenSmoothNormals;
		if (settings.CalcTangentSpace)     flags |= aiProcess_CalcTangentSpace;
		if (settings.FlipUVs)              flags |= aiProcess_FlipUVs;
		if (settings.PreTransformVertices) flags |= aiProcess_PreTransformVertices;
		if (settings.MakeLeftHanded)       flags |= aiProcess_MakeLeftHanded;
		if (settings.FlipWindingOrder)     flags |= aiProcess_FlipWindingOrder;
		if (settings.CoordinateSystem == 2) flags |= aiProcess_ConvertToLeftHanded;

		const aiScene* scene = importer.ReadFile(filepath, flags);

		if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
		{
			ENGINE_LOG_ERROR("ASSIMP ERROR: {0}", importer.GetErrorString());
			return result;
		}

		result.Meshes.reserve(scene->mNumMeshes);
		ExtractNodeData(scene->mRootNode, scene, result.Directory, result.Meshes);
		result.Success = true;
		return result;
	}

	void StaticModel::UploadToGpu(LoadedModelCpuData&& cpuData)
	{
		m_ModelSettings = cpuData.Settings;
		m_FilePath = std::move(cpuData.FilePath);
		m_Directory = std::move(cpuData.Directory);
		m_Meshes.clear();
		m_TextureCache.clear();

		if (!cpuData.Success)
			return;

		auto getOrCreateTexture = [&](const std::string& fullPath) -> Reference<Texture2D> {
			if (fullPath.empty())
				return nullptr;

			auto it = m_TextureCache.find(fullPath);
			if (it != m_TextureCache.end())
				return it->second;

			Reference<Texture2D> texture = Texture2D::Create(fullPath);
			m_TextureCache[fullPath] = texture;
			return texture;
			};

		m_Meshes.reserve(cpuData.Meshes.size());
		for (auto& raw : cpuData.Meshes)
		{
			auto meshMaterial = CreateReference<Material>();
			meshMaterial->DiffuseColor = raw.DiffuseColor;
			meshMaterial->SpecularColor = raw.SpecularColor;
			meshMaterial->Shininess = raw.Shininess;
			meshMaterial->DoubleSided = raw.DoubleSided;
			meshMaterial->DiffuseMap = getOrCreateTexture(raw.DiffuseTexPath);
			meshMaterial->SpecularMap = getOrCreateTexture(raw.SpecularTexPath);
			meshMaterial->NormalMap = getOrCreateTexture(raw.NormalTexPath);

			StaticMesh staticMesh(raw.Vertices, raw.Indices, meshMaterial);
			staticMesh.SetBounds(raw.Bounds);
			m_Meshes.push_back(std::move(staticMesh));
		}
	}

	void StaticModel::processNode(aiNode* node, const aiScene* scene)
	{
		std::vector<RawMeshData> rawMeshes;
		ExtractNodeData(node, scene, m_Directory, rawMeshes);

		for (auto& raw : rawMeshes)
		{
			auto meshMaterial = CreateReference<Material>();
			meshMaterial->DiffuseColor = raw.DiffuseColor;
			meshMaterial->SpecularColor = raw.SpecularColor;
			meshMaterial->Shininess = raw.Shininess;
			meshMaterial->DoubleSided = raw.DoubleSided;
			if (!raw.DiffuseTexPath.empty())  meshMaterial->DiffuseMap = Texture2D::Create(raw.DiffuseTexPath);
			if (!raw.SpecularTexPath.empty()) meshMaterial->SpecularMap = Texture2D::Create(raw.SpecularTexPath);
			if (!raw.NormalTexPath.empty())   meshMaterial->NormalMap = Texture2D::Create(raw.NormalTexPath);

			StaticMesh staticMesh(raw.Vertices, raw.Indices, meshMaterial);
			staticMesh.SetBounds(raw.Bounds);
			m_Meshes.push_back(std::move(staticMesh));
		}
	}

	StaticMesh StaticModel::processMesh(aiMesh* mesh, const aiScene* scene)
	{
		aiNode tempNode;
		unsigned int meshIndex = 0;
		tempNode.mNumMeshes = 1;
		tempNode.mMeshes = &meshIndex;

		aiScene tempScene;
		tempScene.mNumMeshes = 1;
		tempScene.mMeshes = &mesh;
		tempScene.mNumMaterials = scene ? scene->mNumMaterials : 0;
		tempScene.mMaterials = scene ? scene->mMaterials : nullptr;

		std::vector<RawMeshData> rawMeshes;
		ExtractNodeData(&tempNode, &tempScene, m_Directory, rawMeshes);

		const auto& raw = rawMeshes.front();
		auto meshMaterial = CreateReference<Material>();
		meshMaterial->DiffuseColor = raw.DiffuseColor;
		meshMaterial->SpecularColor = raw.SpecularColor;
		meshMaterial->Shininess = raw.Shininess;
		meshMaterial->DoubleSided = raw.DoubleSided;
		if (!raw.DiffuseTexPath.empty())  meshMaterial->DiffuseMap = loadMaterialTexture(scene->mMaterials[mesh->mMaterialIndex], aiTextureType_DIFFUSE);
		if (!raw.SpecularTexPath.empty()) meshMaterial->SpecularMap = loadMaterialTexture(scene->mMaterials[mesh->mMaterialIndex], aiTextureType_SPECULAR);
		if (!raw.NormalTexPath.empty())   meshMaterial->NormalMap = loadMaterialTexture(scene->mMaterials[mesh->mMaterialIndex], aiTextureType_HEIGHT);

		StaticMesh staticMesh(raw.Vertices, raw.Indices, meshMaterial);
		staticMesh.SetBounds(raw.Bounds);
		return staticMesh;
	}

	Reference<Texture2D> StaticModel::loadMaterialTexture(aiMaterial* mat, aiTextureType type)
	{
		if (!mat || mat->GetTextureCount(type) == 0) return nullptr;

		aiString str;
		mat->GetTexture(type, 0, &str);
		std::string path = str.C_Str();

		auto it = m_TextureCache.find(path);
		if (it != m_TextureCache.end())
			return it->second;

		std::string filename = m_Directory + "/" + path;
		Reference<Texture2D> texture = Texture2D::Create(filename);
		m_TextureCache[path] = texture;
		return texture;
	}

}