/*
* If not stated otherwise in this file or this component's LICENSE file the
* following copyright and licenses apply:
*
* Copyright 2024 RDK Management
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
* http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/

#include <string>
#include "AVOutputTV.h"
#include "UtilsIarm.h"
#include "rfcapi.h"

static std::map<std::string, int> supportedSourcemap;
static std::map<std::string, int> supportedPictureModemap;
static std::map<std::string, int> supportedFormatmap;
static bool m_isDalsEnabled = false;

namespace WPEFramework {
namespace Plugin {

    int AVOutputTV::getPictureModeIndex(const std::string& pqparam)
    {
        int index = -1;
        std::map<std::string, int> :: iterator it;

        for(it = supportedPictureModemap.begin(); it != supportedPictureModemap.end(); it++) {
            if (it->first == pqparam) {
                index = it->second;
                break;
            }
        }
        return index;
    }

    int AVOutputTV::getSourceIndex(const std::string& pqparam)
    {
        int index = -1;
        std::map<std::string, int> :: iterator it;

        for(it = supportedSourcemap.begin(); it != supportedSourcemap.end(); it++) {
            if (it->first == pqparam) {
                index = it->second;
                break;
            }
        }
        return index;
    }

    int AVOutputTV::getFormatIndex(const std::string&  pqparam)
    {
        int index = -1;
        std::map<std::string, int> :: iterator it;

        for(it =  supportedFormatmap.begin(); it !=  supportedFormatmap.end(); it++) {
            if (it->first == pqparam) {
                index = it->second;
                break;
            }
        }
        return index;
    }

    int AVOutputTV::getPqParamIndex()
    {
     
        capVectors_t info;

        tvError_t ret = getParamsCaps("VideoSource", info);
        if (ret == tvERROR_NONE) {
            if (info.rangeVector.size() == info.indexVector.size()) {
                for (unsigned int i = 0; i< info.rangeVector.size(); i++) {
                    supportedSourcemap[info.rangeVector[i]] = stoi(info.indexVector[i]);
                }
            }
        }
        else {
            LOGERR("%s: Failed to fetch the source index \n", __FUNCTION__);
            return -1;
        }
      
        info.pqmodeVector.clear();
        info.sourceVector.clear();
        info.formatVector.clear();
	info.indexVector.clear();
	info.rangeVector.clear();

        ret = getParamsCaps("PictureMode", info);
        if (ret == tvERROR_NONE) {
            if (info.rangeVector.size() == info.indexVector.size()) {
                for (unsigned int i = 0; i< info.rangeVector.size(); i++) {
                    supportedPictureModemap[info.rangeVector[i]] = stoi(info.indexVector[i]);
                }
            }
        }
        else {
            LOGERR("%s: Failed to fetch the picture index \n", __FUNCTION__);
            return -1;
        }
        
        info.pqmodeVector.clear();
        info.sourceVector.clear();
        info.formatVector.clear();
	info.indexVector.clear();
        info.rangeVector.clear();

        ret = getParamsCaps( "VideoFormat", info);
        if (ret == tvERROR_NONE) {
            if ( info.rangeVector.size() == info.indexVector.size()) {
                for (unsigned int i = 0; i< info.rangeVector.size(); i++) {
                    supportedFormatmap[info.rangeVector[i]] = stoi(info.indexVector[i]);
                }
            }
        }
        else {
            LOGERR("%s: Failed to fetch the format index \n", __FUNCTION__);
            return -1;
        }

        return 0;
    }
    int AVOutputTV::getParamIndexV2(std::string param, capDetails_t& paramInfo, paramIndex_t& indexInfo)
    {
        LOGINFO("Entry : %s  param : %s pqmode : %s source : %s format : %s\n",
            __FUNCTION__, param.c_str(), paramInfo.pqmode.c_str(), paramInfo.source.c_str(), paramInfo.format.c_str());
        initializeReverseMaps();
        if (paramInfo.source == "none" || paramInfo.source == "Current") {
            tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;
            GetCurrentVideoSource(&currentSource);
            indexInfo.sourceIndex = static_cast<int>(currentSource);
        } else {
            auto it = videoSrcReverseMap.find(paramInfo.source);
            indexInfo.sourceIndex = (it != videoSrcReverseMap.end()) ? static_cast<int>(it->second) : -1;
        }
        if (paramInfo.pqmode == "none" || paramInfo.pqmode == "Current") {
            char picMode[PIC_MODE_NAME_MAX] = {0};
            if (!getCurrentPictureMode(picMode)) {
                LOGERR("Failed to get the Current picture mode\n");
                indexInfo.pqmodeIndex = -1;
            } else {
                std::string local = picMode;
                auto it = pqModeReverseMap.find(local);
                indexInfo.pqmodeIndex = (it != pqModeReverseMap.end()) ? static_cast<int>(it->second) : -1;
            }
        } else {
            auto it = pqModeReverseMap.find(paramInfo.pqmode);
            indexInfo.pqmodeIndex = (it != pqModeReverseMap.end()) ? static_cast<int>(it->second) : -1;
        }
        if (paramInfo.format == "none" || paramInfo.format == "Current") {
            tvVideoFormatType_t currentFormat = VIDEO_FORMAT_NONE;
            GetCurrentVideoFormat(&currentFormat);
            if (currentFormat == VIDEO_FORMAT_NONE) {
                indexInfo.formatIndex = VIDEO_FORMAT_SDR; // Legacy default
            } else {
                indexInfo.formatIndex = static_cast<int>(currentFormat);
            }
        } else {
            auto it = videoFormatReverseMap.find(paramInfo.format);
            indexInfo.formatIndex = (it != videoFormatReverseMap.end()) ? static_cast<int>(it->second) : -1;
        }
        if (param == "CMS") {
            tvDataComponentColor_t level = tvDataColor_NONE;
            if (getCMSColorEnumFromString(paramInfo.color, level) == -1) {
                LOGERR("%s : GetColorEnumFromString Failed!!! ", __FUNCTION__);
                return -1;
            }
            indexInfo.colorIndex = level;
            tvComponentType_t componentLevel;
            if (getCMSComponentEnumFromString(paramInfo.component, componentLevel) == -1) {
                LOGERR("%s : GetComponentEnumFromString Failed!!! ", __FUNCTION__);
                return -1;
            }
            indexInfo.componentIndex = componentLevel;
            LOGINFO("%s colorIndex : %d , componentIndex : %d\n",
                __FUNCTION__, indexInfo.colorIndex, indexInfo.componentIndex);
        }
        if (param == "WhiteBalance") {
            tvWBColor_t level;
            if (getWBColorEnumFromString(paramInfo.color, level) == -1) {
                LOGERR("%s : GetColorEnumFromString Failed!!! ", __FUNCTION__);
                return -1;
            }
            indexInfo.colorIndex = level;
            tvWBControl_t controlLevel;
            if (getWBControlEnumFromString(paramInfo.control, controlLevel) == -1) {
                LOGERR("%s : GetComponentEnumFromString Failed!!! ", __FUNCTION__);
                return -1;
            }
            indexInfo.controlIndex = controlLevel;
            LOGINFO("%s colorIndex : %d , controlIndex : %d\n",
                __FUNCTION__, indexInfo.colorIndex, indexInfo.controlIndex);
        }
        if (indexInfo.sourceIndex == -1 || indexInfo.pqmodeIndex == -1 || indexInfo.formatIndex == -1) {
            return -1;
        }
        LOGINFO("%s: Exit sourceIndex = %d pqmodeIndex = %d formatIndex = %d\n",
            __FUNCTION__, indexInfo.sourceIndex, indexInfo.pqmodeIndex, indexInfo.formatIndex);
        return 0;
    }

    int AVOutputTV::getParamIndex(std::string param, capDetails_t& paramInfo, paramIndex_t& indexInfo)
    {
        LOGINFO("Entry : %s  param : %s pqmode : %s source :%s format :%s\n",__FUNCTION__,param.c_str(),paramInfo.pqmode.c_str(),paramInfo.source.c_str(),paramInfo.format.c_str());

        if( paramInfo.source.compare("none") == 0 || paramInfo.source.compare("Current") == 0 ) {
            tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;
            GetCurrentVideoSource(&currentSource);
            indexInfo.sourceIndex = (int)currentSource;
        }
        else {
            indexInfo.sourceIndex = getSourceIndex(paramInfo.source);
        }
        if( paramInfo.pqmode.compare("none") == 0 || paramInfo.pqmode.compare("Current") == 0) {
            char picMode[PIC_MODE_NAME_MAX]={0};
            if(!getCurrentPictureMode(picMode)) {
                LOGERR("Failed to get the Current picture mode\n");
            }
            else {
                std::string local = picMode;
                indexInfo.pqmodeIndex = getPictureModeIndex(local);
            }
        }
        else {
            indexInfo.pqmodeIndex = getPictureModeIndex(paramInfo.pqmode);
        }

        if( paramInfo.format.compare("none") == 0 || paramInfo.format.compare("Current") == 0) {
            tvVideoFormatType_t currentFormat = VIDEO_FORMAT_NONE;
            GetCurrentVideoFormat(&currentFormat);
            if( VIDEO_FORMAT_NONE == currentFormat ) {
                indexInfo.formatIndex = VIDEO_FORMAT_SDR;
            }
            else {
                indexInfo.formatIndex = (int)currentFormat;
	    }
        }
        else {
            indexInfo.formatIndex = getFormatIndex(paramInfo.format);
        }

        if(param == "CMS")
        {
            tvDataComponentColor_t level = tvDataColor_NONE;
            if ( getCMSColorEnumFromString(paramInfo.color,level ) == -1 ) {
                LOGERR("%s : GetColorEnumFromString Failed!!! ",__FUNCTION__);
                return -1;
            }

            indexInfo.colorIndex = level;

            tvComponentType_t componentLevel;
            if ( getCMSComponentEnumFromString(paramInfo.component,componentLevel ) == -1 ) {
                LOGERR("%s : GetComponentEnumFromString Failed!!! ",__FUNCTION__);
                return -1;
            }

            indexInfo.componentIndex = componentLevel;

            LOGINFO("%s colorIndex : %d , componentIndex : %d\n",__FUNCTION__,indexInfo.colorIndex, indexInfo.componentIndex);
        }

        if(param == "WhiteBalance")
        {
            tvWBColor_t level;
            if ( getWBColorEnumFromString(paramInfo.color,level ) == -1 ) {
                LOGERR("%s : GetColorEnumFromString Failed!!! ",__FUNCTION__);
                return -1;
            }

            indexInfo.colorIndex = level;

            tvWBControl_t controlLevel;
            if ( getWBControlEnumFromString(paramInfo.control,controlLevel ) == -1 ) {
                LOGERR("%s : GetComponentEnumFromString Failed!!! ",__FUNCTION__);
                return -1;
            }

            indexInfo.controlIndex = controlLevel;

            tvColorTemp_t colorTemp;
            if ( getColorTempEnumFromString(paramInfo.colorTemperature,colorTemp ) == -1 ) {
                LOGERR("%s : getColorTempEnumFromString failed for colorTemperature '%s'", __FUNCTION__, paramInfo.colorTemperature.c_str());
                return -1;
            }

            indexInfo.colorTempIndex = colorTemp;

            LOGINFO("%s colorIndex : %d , controlIndex : %d , colorTempIndex : %d \n",__FUNCTION__,indexInfo.colorIndex, indexInfo.controlIndex, indexInfo.colorTempIndex);

        }

        // Coverity fix: Compare with 255 instead of -1 since paramIndex_t uses uint8_t
        // When get*Index() functions return -1 (error), it wraps to 255 in uint8_t
        if (indexInfo.sourceIndex == 255 || indexInfo.pqmodeIndex == 255 || indexInfo.formatIndex == 255) {
	        return -1;
    	}
        LOGINFO("%s: Exit sourceIndex = %d pqmodeIndex = %d formatIndex = %d\n",__FUNCTION__,indexInfo.sourceIndex,indexInfo.pqmodeIndex,indexInfo.formatIndex);

        return 0;
    }

    int AVOutputTV::getDolbyModeIndex(const char * dolbyMode)
    {
        int mode = -1;
        tvDolbyMode_t dolbyModes[tvMode_Max] = { tvDolbyMode_Invalid };
        tvDolbyMode_t *dolbyModesPtr[tvMode_Max] = { 0 };
        unsigned short totalAvailable = 0;

        for (int i = 0; i < tvMode_Max; i++)
        {
            dolbyModesPtr[i] = &dolbyModes[i];
        }

        // Set an initial value to indicate the mode type
        dolbyModes[0] = tvDolbyMode_Dark;

        tvError_t ret = GetTVSupportedDolbyVisionModes(dolbyModesPtr, &totalAvailable);
        if (ret == tvERROR_NONE) {
            for (int count = 0; count < totalAvailable; count++) {
                if (dolbyMode != nullptr &&
                    strncasecmp(dolbyMode, getDolbyModeStringFromEnum(dolbyModes[count]).c_str(),
                                strlen(dolbyMode)) == 0) {
                    mode = dolbyModes[count];
                    break;
                }
            }
        } else {
            LOGERR("%s: GetTVSupportedDolbyVisionModes failed: %d", __FUNCTION__, ret);
        }
        if (mode == -1) {
            LOGERR("%s: Dolby Vision mode '%s' is not supported", __FUNCTION__, dolbyMode);
        }
        return mode;
    }

    int AVOutputTV::getHDRModeIndex(const std::string HDRMode, const std::string format,tvDolbyMode_t &value) {
        // Create a map to associate format-mode pairs with enum values
        int ret = 0;
        static const std::unordered_map<std::string, tvDolbyMode_t> hdrModeIndexMap = {
	    {"DVDark", tvDolbyMode_Dark},
            {"DVBright", tvDolbyMode_Bright},
            {"DVGame", tvDolbyMode_Game},
            {"HDR10Dark", tvHDR10Mode_Dark},
            {"HDR10Bright", tvHDR10Mode_Bright},
            {"HDR10Game", tvHDR10Mode_Game},
            {"HLGDark", tvHLGMode_Dark},
            {"HLGBright", tvHLGMode_Bright},
            {"HLGGame", tvHLGMode_Game}
        };

        // Create the key by concatenating the format and HDRMode
        std::string key = format+HDRMode;

        // Look up the key in the map
        auto it = hdrModeIndexMap.find(key);
        if (it != hdrModeIndexMap.end()) {
            value = it->second;
            ret = 0;
        } else {
            LOGERR("%s : Invalid format/mode\n",__FUNCTION__);
            ret = -1;
        }
        return ret;
    }

    tvDimmingMode_t AVOutputTV::getDimmingModeIndex(std::string mode)
    {
        tvDimmingMode_t index = tvDimmingMode_MAX;

        if(mode.compare("Local") == 0 ) {
            index=tvDimmingMode_Local;
	}
        else if(mode.compare("Fixed") == 0 ) {
            index=tvDimmingMode_Fixed;
	}
        else if(mode.compare("Global") == 0 ) {
            index=tvDimmingMode_Global;
	}
        else {
            LOGINFO("Return Default Dimmingmode:%d!!!\n",index);
	}

        return index;
    }

    bool AVOutputTV::isIncluded(const std::set<string>& set1,const std::set<string>& set2)
    {
        for( const auto& element : set2) {
            if(set1.find(element) == set1.end()) {
                return false;
            }
        }
        return true;
    }

    bool AVOutputTV::isSetRequired(std::string pqmode,std::string source,std::string format)
    {
        bool ret=false;
        char picMode[PIC_MODE_NAME_MAX]={0};
        tvError_t retVal = tvERROR_NONE;
        tvVideoSrcType_t sourceIndex = VIDEO_SOURCE_IP;
        std::string currentPicMode;
        std::string currentSource;
        std::string currentFormat;

        //GetCurrent pqmode
        if(!getCurrentPictureMode(picMode)) {
            LOGERR("Failed to get the current picture mode\n");
	}

        currentPicMode = picMode; //Convert to string

        //GetCurrentVideoSource
        retVal = GetCurrentVideoSource(&sourceIndex);
        if(retVal != tvERROR_NONE) {
            LOGERR("%s : GetCurrentVideoSource( ) Failed\n",__FUNCTION__);
            return false;
        }
        currentSource = convertSourceIndexToString(sourceIndex);
        //GetCurrentFormat
        tvVideoFormatType_t formatIndex = VIDEO_FORMAT_NONE;
        GetCurrentVideoFormat(&formatIndex);
        if ( formatIndex  == VIDEO_FORMAT_NONE) {
	    formatIndex = VIDEO_FORMAT_SDR;
	}
        currentFormat = convertVideoFormatToString(formatIndex);

        if( ( (pqmode.find(currentPicMode) != std::string::npos) || (pqmode.compare("Global") == 0)  || (pqmode.compare("Current") == 0) ||
            (pqmode.compare("none") == 0) ) &&
           ((source.find(currentSource) != std::string::npos)  || (source.compare("Global") == 0) || (source.compare("Current") == 0) ||
            (source.compare("none") == 0) ) &&
           ( (format.find(currentFormat) !=  std::string::npos) || (format.compare("Global") == 0) || (format.compare("Current") == 0) ||
             (format.compare("none") == 0) ) ) {
            ret=true;
	}

        return ret;
    }

    int AVOutputTV::isPlatformSupport(const std::string& pqparam)
    {
        capVectors_t vectorInfo;

        tvError_t ret = getParamsCaps(pqparam,vectorInfo);

        if (ret != tvERROR_NONE) {
           LOGINFO("%s: failed to get the capability \n", __FUNCTION__);
           return -1;
        }
        else {
            if(vectorInfo.isPlatformSupportVector[0].compare("true") != 0) {
                LOGERR("%s: platform support not available\n", __FUNCTION__);
                return -1;
            }
        }
        return 0;
    }

    void AVOutputTV::spliltCapablities( capVectors_t& vectorInfo, const capDetails_t& stringInfo)
    {
        std::vector<std::pair<std::stringstream, std::vector<std::string>&>> streamVector;

         // Initializing the streamVector with stringstreams and corresponding vectors
        streamVector.push_back({std::stringstream(stringInfo.range), vectorInfo.rangeVector});
        streamVector.push_back({std::stringstream(stringInfo.pqmode), vectorInfo.pqmodeVector});
        streamVector.push_back({std::stringstream(stringInfo.format), vectorInfo.formatVector});
        streamVector.push_back({std::stringstream(stringInfo.source), vectorInfo.sourceVector});
        streamVector.push_back({std::stringstream(stringInfo.isPlatformSupport), vectorInfo.isPlatformSupportVector});
        streamVector.push_back({std::stringstream(stringInfo.index), vectorInfo.indexVector});
        streamVector.push_back({std::stringstream(stringInfo.color), vectorInfo.colorVector});
        streamVector.push_back({std::stringstream(stringInfo.component), vectorInfo.componentVector});
        streamVector.push_back({std::stringstream(stringInfo.colorTemperature), vectorInfo.colorTempVector});
	streamVector.push_back({std::stringstream(stringInfo.control), vectorInfo.controlVector});

        for (auto& pair : streamVector) {
            std::stringstream& ss = pair.first;
            std::vector<std::string>& vec = pair.second;
    
            std::string token;
            while (getline(ss, token, ',')) {
                vec.push_back(token);
            }
        }
    }
    
    bool AVOutputTV::isCapabilityCheckPassed( const std::string& param, const capDetails_t& inputInfo )
    {

        capDetails_t paramInfo;

        std::set<string> pqmodeCapSet;
        std::set<string> formatCapSet;
        std::set<string> sourceCapset;
        std::set<string> pqmodeInputSet;
        std::set<string> formatInputSet;
        std::set<string> sourceInputSet;


        if( ReadCapablitiesFromConf( param, paramInfo ) != 0 ) {
            LOGINFO( "%s: readCapablitiesFromConf Failed !!!\n",__FUNCTION__);
            return false;
        }

        if( param == "CMS")
        {
            // Check color
            if (! checkCMSColorAndComponentCapability(paramInfo.color, inputInfo.color)) {
                LOGINFO( "%s:CMS color Capability Failed CapColor : %s inputColor : %s!!!\n",__FUNCTION__,paramInfo.color.c_str(), inputInfo.color.c_str());
                return false;
            }

            // Check component
            if (! checkCMSColorAndComponentCapability(paramInfo.component, inputInfo.component)) {
                LOGINFO( "%s:CMS component Capability capComponent : %s inputComponent : %s Failed!!!.\n",__FUNCTION__,paramInfo.component.c_str(), inputInfo.component.c_str());
                return false;
            }
        }
        else if( param == "WhiteBalance")
        {
            if ( ( paramInfo.color.find(inputInfo.color) == std::string::npos ) || ( paramInfo.control.find(inputInfo.control) == std::string::npos) || ( paramInfo.colorTemperature.find(inputInfo.colorTemperature) == std::string::npos) )
                return false;
        }
        //Compare capabilityInfo with Input params

        //1.convertCapability Info to set for comparison
        spliltStringsAndConvertToSet( paramInfo.pqmode, paramInfo.format, paramInfo.source, pqmodeCapSet, formatCapSet, sourceCapset);

        //2.convert Application Input Info to set for comparison
        spliltStringsAndConvertToSet( inputInfo.pqmode, inputInfo.format, inputInfo.source, pqmodeInputSet, formatInputSet, sourceInputSet );

        //3.Compare Each pqmode/format/source InputInfo against CapabilityInfo
        if ( isIncluded(pqmodeCapSet,pqmodeInputSet) && isIncluded(formatCapSet,formatInputSet) && isIncluded(sourceCapset,sourceInputSet) ) {
            LOGINFO("%s : Capability Check passed \n", __FUNCTION__);
            return true;
        }
        else {
            LOGERR("%s : Capability Check Failed \n", __FUNCTION__);
            return false;
        }
    }

    int AVOutputTV::parsingSetInputArgument(const JsonObject& parameters, std::string pqparam,capDetails_t& paramInfo) {

        JsonArray sourceArray;
        JsonArray pqmodeArray;
        JsonArray formatArray;


        pqmodeArray = parameters.HasLabel("pictureMode") ? parameters["pictureMode"].Array() : JsonArray();
        for (int i = 0; i < pqmodeArray.Length(); ++i) {
            paramInfo.pqmode += pqmodeArray[i].String();
            if (i != (pqmodeArray.Length() - 1) ) {
                paramInfo.pqmode += ",";
            }
        }

        sourceArray = parameters.HasLabel("videoSource") ? parameters["videoSource"].Array() : JsonArray();
        for (int i = 0; i < sourceArray.Length(); ++i) {
            paramInfo.source += sourceArray[i].String();
            if (i != (sourceArray.Length() - 1) ) {
                paramInfo.source += ",";
	        }
        }

        formatArray = parameters.HasLabel("videoFormat") ? parameters["videoFormat"].Array() : JsonArray();
        for (int i = 0; i < formatArray.Length(); ++i) {
            paramInfo.format += formatArray[i].String();
            if (i != (formatArray.Length() - 1) ) {
                paramInfo.format += ",";
            }
        }

	    if (paramInfo.source.empty()) {
            paramInfo.source = "Global";
	    }
        if (paramInfo.pqmode.empty()) {
            paramInfo.pqmode = "Global";
	    }
        if (paramInfo.format.empty()) {
            paramInfo.format = "Global";
	    }

        if( pqparam.compare("WhiteBalance") == 0 )
        {
            if ( paramInfo.color.empty() )
              paramInfo.color = "Global";

            if ( paramInfo.control.empty() )
              paramInfo.control = "Global";

            if ( paramInfo.colorTemperature.empty() )
              paramInfo.colorTemperature = "Global";
        }

        if( pqparam.compare("CMS") == 0 )
        {
            if ( paramInfo.color.empty() )
              paramInfo.color = "Global";

            if ( paramInfo.component.empty() )
              paramInfo.component = "Global";
        }

        if (convertToValidInputParameter(pqparam, paramInfo) != 0) {
            LOGERR("%s: Failed to convert the input paramters. \n", __FUNCTION__);
            return -1;
        }

        return 0;
    }

    int AVOutputTV::parsingGetInputArgument(const JsonObject& parameters, std::string pqparam, capDetails_t& info)
    {                                     
        info.pqmode = parameters.HasLabel("pictureMode") ? parameters["pictureMode"].String() : "";

        info.source = parameters.HasLabel("videoSource") ? parameters["videoSource"].String() : "";

        info.format = parameters.HasLabel("videoFormat") ? parameters["videoFormat"].String() : "";

        if ( (info.source.compare("Global") == 0) || (info.pqmode.compare("Global") == 0) || (info.format.compare("Global") == 0) ) {
            LOGERR("%s: get cannot fetch the Global inputs \n", __FUNCTION__);
            return -1;
        }

        if (info.source.empty()) {
	       info.source = "Current";
        }
        if (info.pqmode.empty()) {
	        info.pqmode = "Current";
	    }
        if (info.format.empty()) {
	        info.format = "Current";
        }

        if (convertToValidInputParameter(pqparam,info) != 0) {
            LOGERR("%s: Failed to convert the input paramters. \n", __FUNCTION__);
            return -1;
        }

        return 0;
    }

    void AVOutputTV::spliltStringsAndConvertToSet( std::string pqmodeInfo,std::string formatInfo,std::string sourceInfo,std::set<string> &pqmode, std::set<string> &format, std::set<string> &source)
    {
        std::string token;
        std::stringstream pqmodeStream(pqmodeInfo);
        std::stringstream formatStream(formatInfo);
        std::stringstream sourceStream(sourceInfo);

        while( getline(pqmodeStream,token,',') ) {
            pqmode.insert( token );
            token.clear();
        }

        while( getline(formatStream,token,',') ) {
            format.insert( token );
            token.clear();
        }

        while( getline(sourceStream,token,',')) {
            source.insert( token );
            token.clear();
        }
    }

    int AVOutputTV::validateIntegerInputParameter(std::string param, int inputValue)
    {
        capVectors_t info;
        tvError_t ret = getParamsCaps(param, info);

        if (ret != tvERROR_NONE) {
            LOGERR("Failed to fetch the range capability[%s] \n", param.c_str());
            return -1;
        }

        if ( (param == "Brightness") || (param == "Contrast") ||
             (param == "Sharpness") || (param == "Saturation") ||
             (param == "Hue") || (param == "WhiteBalance") ||
            (param == "CMS") || (param == "Backlight") ||
            (param == "WhiteBalance") || (param == "LowLatencyState") ) {
            if (inputValue < stoi(info.rangeVector[0]) || inputValue > std::stoi(info.rangeVector[1])) {
                LOGERR("wrong Input value[%d]", inputValue);
                return -1;
            }
        }
        return 0;
    }

    int AVOutputTV::fetchCapablities(string pqparam, capDetails_t& info) {

       capVectors_t vectorInfo;

       tvError_t ret = tvERROR_NONE;

       ret = getParamsCaps(pqparam, vectorInfo);

       if (ret != tvERROR_NONE) {
           LOGINFO("%s: failed to get the capability \n", __FUNCTION__);
           return -1;
       }

       if (vectorInfo.sourceVector.size() != 0) {
            info.source = convertToString(vectorInfo.sourceVector);
       }

       if (vectorInfo.pqmodeVector.size() != 0) {
            info.pqmode = convertToString(vectorInfo.pqmodeVector);
       }

       if (vectorInfo.formatVector.size() != 0) {
            info.format = convertToString(vectorInfo.formatVector);
       }

       if (vectorInfo.colorVector.size() != 0) {
            info.color = convertToString(vectorInfo.colorVector);
       }

       if (vectorInfo.componentVector.size() != 0) {
            info.component = convertToString(vectorInfo.componentVector);
       }

       if (vectorInfo.controlVector.size() != 0) {
            info.control = convertToString(vectorInfo.controlVector);
       }

       if (vectorInfo.colorTempVector.size() != 0) {
            info.colorTemperature = convertToString(vectorInfo.colorTempVector);
       }

       return 0;
    }

    int AVOutputTV::validateInputParameter(std::string param, std::string inputValue)
    {

        capVectors_t info;

        tvError_t ret = getParamsCaps( param, info);

        if (ret != tvERROR_NONE) {
            LOGERR("Failed to fetch the range capability[%s] \n", param.c_str());
            return -1;
        }

        if ( (param == "ColorTemperature") ||
             (param == "DimmingMode") || (param == "AutoBacklightMode") ||
             (param == "DolbyVisionMode") ||
            (param == "HDRMode") || (param == "AspectRatio") || (param == "PictureMode")  ) {
            auto iter = find(info.rangeVector.begin(), info.rangeVector.end(), inputValue);

            if (iter == info.rangeVector.end()) {
                LOGERR("Not a valid input value[%s].\n", inputValue.c_str());
                return -1;
            }
        }
        return 0;
    }

    tvError_t AVOutputTV::initializeBacklightMode()
    {
        TR181_ParamData_t param;
        tvError_t ret = tvERROR_NONE;
        tvBacklightMode_t blMode = tvBacklightMode_NONE;

        memset(&param, 0, sizeof(param));

        if (isPlatformSupport("AutoBacklightMode") != 0) {
            LOGWARN("AutoBacklightMode not supported by platform\n");
            return tvERROR_OPERATION_NOT_SUPPORTED;
        }

        tr181ErrorCode_t err = getLocalParam(rfc_caller_id, AVOUTPUT_AUTO_BACKLIGHT_MODE_RFC_PARAM, &param);
        if ( tr181Success == err )
        {
            LOGINFO("getLocalParam for %s is %s\n", AVOUTPUT_AUTO_BACKLIGHT_MODE_RFC_PARAM, param.value);
            
            const std::string mode(param.value);

            if (mode == "none") {
                blMode = tvBacklightMode_NONE;
            }
            else if (mode == "Manual"){
                blMode = tvBacklightMode_MANUAL;
            }
            else if (mode == "Ambient"){
                blMode = tvBacklightMode_AMBIENT;
            }
            else if (mode == "Eco"){
                blMode = tvBacklightMode_ECO;
            }
            else {
                blMode = tvBacklightMode_NONE;
            }

            ret = SetCurrentBacklightMode(blMode);
            if(ret != tvERROR_NONE) {
                LOGWARN("Autobacklight Mode set failed: %s\n",getErrorString(ret).c_str());
            }
            else {
                LOGINFO("Exit : Autobacklight Mode set successfully, value: %s\n", param.value);
            }
        }
        else
        {
            LOGWARN("getLocalParam for %s Failed : %s, falling back to pq.db default\n", AVOUTPUT_AUTO_BACKLIGHT_MODE_RFC_PARAM, getTR181ErrorString(err));
            ret = setDefaultAutoBacklightMode();
            if (ret != tvERROR_NONE) {
                LOGWARN("setDefaultAutoBacklightMode failed: %s\n", getErrorString(ret).c_str());
            }
        }

        return ret;
    }

    tvError_t AVOutputTV::initializeAspectRatio()
    {
        TR181_ParamData_t param;
        tvError_t ret = tvERROR_NONE;
        tvDisplayMode_t mode = tvDisplayMode_MAX;

        memset(&param, 0, sizeof(param));

        tr181ErrorCode_t err = getLocalParam(rfc_caller_id, AVOUTPUT_ASPECTRATIO_RFC_PARAM, &param);
        if (tr181Success == err)
        {
            LOGINFO("getLocalParam for %s is %s\n", AVOUTPUT_ASPECTRATIO_RFC_PARAM, param.value);

            const std::string storedMode(param.value);
            if (storedMode == "16:9" || storedMode == "TV 16X9 STRETCH") {
                mode = tvDisplayMode_16x9;
            }
            else if (storedMode == "4:3" || storedMode == "TV 4X3 PILLARBOX") {
                mode = tvDisplayMode_4x3;
            }
            else if (storedMode == "Full" || storedMode == "TV FULL") {
                mode = tvDisplayMode_FULL;
            }
            else if (storedMode == "Normal" || storedMode == "TV NORMAL") {
                mode = tvDisplayMode_NORMAL;
            }
            else if (storedMode == "TV AUTO") {
                mode = tvDisplayMode_AUTO;
            }
            else if (storedMode == "TV DIRECT") {
                mode = tvDisplayMode_DIRECT;
            }
            else if (storedMode == "TV ZOOM") {
                mode = tvDisplayMode_ZOOM;
            }
            else {
                mode = tvDisplayMode_AUTO;
            }

            m_videoZoomMode = mode;
            ret = setAspectRatioZoomSettings(mode);
            if (ret != tvERROR_NONE) {
                LOGERR("AspectRatio set failed: %s\n", getErrorString(ret).c_str());
            }
        }
        else
        {
            LOGWARN("getLocalParam for %s Failed : %s, falling back to pq.db default\n", AVOUTPUT_ASPECTRATIO_RFC_PARAM, getTR181ErrorString(err));
            ret = setDefaultAspectRatio();
            if (ret != tvERROR_NONE) {
                LOGWARN("setDefaultAspectRatio failed: %s\n", getErrorString(ret).c_str());
            }
        }

        return ret;
    }

    tvError_t AVOutputTV::initializePictureMode()
    {
        tvError_t ret = tvERROR_NONE;
        TR181_ParamData_t param;
        tvVideoSrcType_t current_source = VIDEO_SOURCE_IP;
        std::string tr181_param_name = "";
        tvVideoFormatType_t current_format = VIDEO_FORMAT_NONE;

        GetCurrentVideoFormat(&current_format);
        if ( current_format  == VIDEO_FORMAT_NONE) {
	    current_format  = VIDEO_FORMAT_SDR;
	}
        // get current source
        GetCurrentVideoSource(&current_source);

        tr181_param_name += (m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED) ?
                            std::string(AVOUTPUT_SOURCE_PICTUREMODE_STRING_RFC_PARAM) :
                            std::string(AVOUTPUT_V2_SOURCE_PICTUREMODE_STRING_RFC_PARAM);
        tr181_param_name += "."+convertSourceIndexToStringV2(current_source)+"."+"Format."+convertVideoFormatToStringV2(current_format)+"."+"PictureModeString";
        tr181ErrorCode_t err = getLocalParam(rfc_caller_id, tr181_param_name.c_str(), &param);
        if ( tr181Success == err ) {
            ret = SetTVPictureMode(param.value);

            if(ret != tvERROR_NONE) {
                LOGWARN("Picture Mode set failed: %s\n",getErrorString(ret).c_str());
            }
            else {
                LOGINFO("Picture Mode initialized successfully, tr181 value [%s] value: %s\n", tr181_param_name.c_str(),
                        param.value);
            }
        }
        else {
            LOGWARN("getLocalParam for %s Failed : %s, falling back to HAL default\n", tr181_param_name.c_str(), getTR181ErrorString(err));
            tvPQModeIndex_t defaultIndex = PQ_MODE_INVALID;
            tvError_t halRet = GetDefaultPQMode(current_source, current_format, &defaultIndex);
            if (halRet == tvERROR_NONE) {
                std::string defaultMode;
                if (m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED)
                    defaultMode = convertPictureIndexToString(defaultIndex);
                else
                    defaultMode = convertPictureIndexToStringV2(defaultIndex);
                if (!defaultMode.empty()) {
                    ret = SetTVPictureMode(defaultMode.c_str());
                    if (ret != tvERROR_NONE) {
                        LOGWARN("Picture Mode set from HAL default failed: %s\n", getErrorString(ret).c_str());
                    } else {
                        LOGINFO("Picture Mode initialized from HAL default: %s\n", defaultMode.c_str());
                    }
                } else {
                    LOGERR("Failed to convert default picture mode index %d to string\n", defaultIndex);
                    ret = tvERROR_GENERAL;
                }
            } else {
                LOGERR("GetDefaultPQMode failed for source=%d format=%d\n", current_source, current_format);
                ret = tvERROR_GENERAL;
            }
        }

        return ret;
    }

    std::string AVOutputTV::convertToString(std::vector<std::string> vec_strings)
    {
        std::string result = std::accumulate(vec_strings.begin(), vec_strings.end(), std::string(),
            [](const std::string& a, const std::string& b) -> std::string {
                return a.empty() ? b : a + "," + b;
            });
        return result;
    }

    int AVOutputTV::convertToValidInputParameter(const std::string& pqparam, capDetails_t& info)
    {

        LOGINFO("Entry %s source %s pqmode %s format %s \n", __FUNCTION__, info.source.c_str(), info.pqmode.c_str(), info.format.c_str());

        capDetails_t localInfo;
        if (fetchCapablities(pqparam, localInfo) != 0) {
            LOGINFO("%s, Failed to get capability fo %s\n", __FUNCTION__,pqparam.c_str());
            return -1;
        }
        
        // converting pq to valid paramter format
        if (info.pqmode == "Global") {
            info.pqmode = localInfo.pqmode;
        }
        else if (info.pqmode == "Current") {
            char picMode[PIC_MODE_NAME_MAX]={0};
            if(!getCurrentPictureMode(picMode)) {
                LOGINFO("Failed to get the Current picture mode\n");
                return -1;
            }
            else {
                info.pqmode = picMode;
            }
        }

        if (info.source == "Global") {
            info.source = localInfo.source;
        }
        else if (info.source == "Current") {
            tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;
            tvError_t ret = GetCurrentVideoSource(&currentSource);

            if(ret != tvERROR_NONE) {
                LOGWARN("%s: GetCurrentVideoSource( ) Failed \n",__FUNCTION__);
                return -1;
            }
            info.source = convertSourceIndexToString(currentSource);
        }

        //convert format into valid parameter
        if (info.format == "Global") {
            info.format = localInfo.format;
        }
        else if (info.format == "Current") {
            tvVideoFormatType_t formatIndex = VIDEO_FORMAT_NONE;
            GetCurrentVideoFormat(&formatIndex);
            if ( formatIndex  == VIDEO_FORMAT_NONE) {
                formatIndex  = VIDEO_FORMAT_SDR;
	        }
            info.format = convertVideoFormatToString(formatIndex);
        }

        //convert WB and CMS params
        if( pqparam.compare("WhiteBalance") == 0 )
        {
            if( info.control.compare("Global") == 0 )
            {
                info.control = localInfo.control;       
            }
            
            if( info.color.compare("Global") == 0 )
            {
                info.color = localInfo.color;       
            }

            if( info.colorTemperature.compare("Global") == 0 )
            {
                info.colorTemperature= localInfo.colorTemperature;     
            }

            LOGINFO("%s : control : %s color : %s colorTemp : %s \n",__FUNCTION__,info.control.c_str(),info.color.c_str(),info.colorTemperature.c_str());
            
        }

        if( pqparam.compare("CMS") == 0 )
        {
            if( info.component.compare("Global") == 0 )
            {
                info.component = localInfo.component;       
            }
            
            if( info.color.compare("Global") == 0 )
            {
                info.color = localInfo.color;       
            }

            LOGINFO("%s : component : %s color : %s \n",__FUNCTION__,info.component.c_str(),info.color.c_str());
        }

        LOGINFO("Exit %s source %s pqmode %s format %s \n", __FUNCTION__, info.source.c_str(), info.pqmode.c_str(), info.format.c_str());
        return 0;
    }

    string AVOutputTV::convertSourceIndexToString(int source)
    {
        std::string ret;
        std::map<std::string, int> :: iterator it;
        for (it = supportedSourcemap.begin(); it != supportedSourcemap.end(); it++) {
            if (it->second == source) {
                ret = it->first;
                break;
            }
        }
        return ret;
    }

    string AVOutputTV::convertVideoFormatToString(int format)
    {
        std::string ret;
        std::map<std::string, int> :: iterator it;
        for (it = supportedFormatmap.begin(); it != supportedFormatmap.end(); it++) {
            if (it->second == format) {
                ret = it->first;
                break;
            }
        }
        return ret;
    }

    string AVOutputTV::convertPictureIndexToString(int pqmode)
    {
        std::string ret;
        std::map<std::string, int> :: iterator it;
        for(it = supportedPictureModemap.begin(); it != supportedPictureModemap.end(); it++) {
            if (it->second == pqmode) {
                ret = it->first;
                break;
            }
        }
        return ret;
    }

    tvError_t AVOutputTV::updateAVoutputTVParamToHALV2( std::string forParam, paramIndex_t indexInfo, int value, bool setNotDelete)
    {
        tvError_t ret = tvERROR_NONE;
        std::string key;

        // Generate storage key based on parameter type
        if (forParam.compare("WhiteBalance") == 0) {
            if (m_wbStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
                generateStorageIdentifierWB(key, forParam, indexInfo);
            } else {
                generateStorageIdentifierWBV2(key, forParam, indexInfo);
            }
        }
        else {
            generateStorageIdentifierV2(key, forParam, indexInfo);
        }

        if (key.empty()) {
            LOGERR("%s generateStorageIdentifier failed\n", __FUNCTION__);
            return tvERROR_GENERAL;
        }

        tr181ErrorCode_t err = tr181Success;

        if (setNotDelete) {
            std::string toStore = std::to_string(value);

            // Map parameters to their string transformation logic (if applicable)
            std::map<std::string, std::function<void(int, std::string&)>> fnMap = {
                {"ColorTemp", [this](int v, std::string& s) { getColorTempStringFromEnum(v, s); }},
                {"DimmingMode", [this](int v, std::string& s) { getDimmingModeStringFromEnum(v, s); }},
                {"ZoomMode", [this](int v, std::string& s) { getDisplayModeStringFromEnum(v, s); }},
                {"BacklightMode", [this](int v, std::string& s) { getBacklightModeStringFromEnum(v, s); }},
                {"SDRGamma", [this](int v, std::string& s) { getSdrGammaStringFromEnum(static_cast<tvSdrGamma_t>(v), s); }}
            };

            // If there's a custom string conversion for this parameter, apply it
            auto it = fnMap.find(forParam);
            if (it != fnMap.end()) {
                it->second(value, toStore);
            }
            // Set the value using TR-181
            err = setLocalParam(rfc_caller_id, key.c_str(), toStore.c_str());
        }
        else
        {
            // Delete the value using TR-181
            err = clearLocalParam(rfc_caller_id, key.c_str());
        }

        if (err != tr181Success) {
            LOGERR("%s: %s for %s Failed : %s\n",__FUNCTION__, setNotDelete ? "Set" : "Delete", key.c_str(), getTR181ErrorString(err));
            ret = tvERROR_GENERAL;
        }

        return ret;
    }

    tvError_t AVOutputTV::updateAVoutputTVParamToHAL(std::string forParam, paramIndex_t indexInfo, int value,bool setNotDelete)
    {
        tvError_t ret = tvERROR_NONE;
        std::string key;

        if( forParam.compare("CMS") == 0 )
            generateStorageIdentifierCMS(key,forParam,indexInfo);
        else if( forParam.compare("WhiteBalance") == 0 ) 
            generateStorageIdentifierWB(key,forParam,indexInfo);
        else 
            generateStorageIdentifier(key,forParam,indexInfo);

        if(key.empty()) {
            LOGERR("%s generateStorageIdentifierDirty failed\n", __FUNCTION__);
            ret = tvERROR_GENERAL;
        }
        else {
            tr181ErrorCode_t err  = tr181Success;
            if(setNotDelete) {
                std::string toStore = std::to_string(value);
                if (forParam.compare("ColorTemp") == 0) {
                    getColorTempStringFromEnum(value, toStore);
                }
                else if(forParam.compare("DimmingMode") == 0 ) {
                    getDimmingModeStringFromEnum(value, toStore);
                }
                else if (forParam.compare("DolbyVisionMode") == 0 || forParam.compare("HDRMode") == 0 ) {
                    toStore = getDolbyModeStringFromEnum((tvDolbyMode_t)value);
                }
                err = setLocalParam(rfc_caller_id, key.c_str(),toStore.c_str());

            }
            else
            {
                err = clearLocalParam(rfc_caller_id, key.c_str());
            }

            if ( err != tr181Success ) {
                LOGERR("%s for %s Failed : %s\n", setNotDelete?"Set":"Delete", key.c_str(), getTR181ErrorString(err));
                ret = tvERROR_GENERAL;
            }
        }
        return ret;
    }

    int AVOutputTV::updateAVoutputTVParam(
        const std::string& action,
        const std::string& tr181ParamName,
        const capDetails_t& info,
        tvPQParameterIndex_t pqParamIndex,
        int level)
    {

        valueVectors_t values;
        capDetails_t localInfo = info;

        // Check for the platform support for the parameter.
        if( isPlatformSupport(tr181ParamName) != 0 ) {
            LOGERR("%s: Block set/reset/sync for unsupported feature %s\n", __FUNCTION__, tr181ParamName.c_str());
            return -1;
        }

        if (getSaveConfig(tr181ParamName, localInfo, values) != 0) {
            LOGERR("%s: Failed to get the saved config for parameter %s\n", __FUNCTION__, tr181ParamName.c_str());
            return -1;
        }

        LOGINFO("%s: Entry param : %s Action : %s pqmode : %s source :%s format :%s color:%s component:%s control:%s\n",__FUNCTION__,tr181ParamName.c_str(),action.c_str(),localInfo.pqmode.c_str(),localInfo.source.c_str(),localInfo.format.c_str(),localInfo.color.c_str(),localInfo.component.c_str(),localInfo.control.c_str() );

        int ret = 0;

        if( tr181ParamName == "HDRMode" || tr181ParamName == "DolbyVisionMode") {
            // For HDR and Dolby Vision mode changes, we want to execute immediately to ensure the changes take effect without delay.
            ret = updateAVoutputTVParamImplementation(
                action, tr181ParamName,
                pqParamIndex, level,
                values);
            LOGINFO("Exit : %s\n", __FUNCTION__);
            return ret;
        }

        // ---- Current context
        tvVideoSrcType_t currentSrc = VIDEO_SOURCE_IP;
        tvVideoFormatType_t currentFmt = VIDEO_FORMAT_SDR;
        tvPQModeIndex_t currentPQMode = PQ_MODE_STANDARD;
        char picMode[PIC_MODE_NAME_MAX] = {0};

        GetCurrentVideoSource(&currentSrc);
        GetCurrentVideoFormat(&currentFmt);

        if ( currentFmt == VIDEO_FORMAT_NONE ) {
            currentFmt = VIDEO_FORMAT_SDR;
        }

        if(!getCurrentPictureMode(picMode)) {
            LOGERR("Failed to get the Current picture mode\n");
        }
        else {
            std::string local = picMode;
            int pictureModeIndex = getPictureModeIndex(local);
            if (pictureModeIndex < 0) {
                LOGERR("Failed to get the Current picture mode index\n");
                currentPQMode = PQ_MODE_STANDARD;
            }
            else {
                currentPQMode = (tvPQModeIndex_t)pictureModeIndex;
            }
        }

        bool hasCurrent = false;

        for (auto src : values.sourceValues) {
            if (src != currentSrc) continue;

            for (auto mode : values.pqmodeValues) {
                if (mode != currentPQMode) continue;

                for (auto fmt : values.formatValues) {
                    if (fmt == currentFmt) {
                        hasCurrent = true;
                        break;
                    }
                }
                if (hasCurrent) break;
            }
            if (hasCurrent) break;
        }

        std::vector<paramIndex_t> skipTuples;

        // Execute current immediately, then skip only the exact current tuple in the queued pass.
        if (hasCurrent) {
            LOGINFO("%s: Executing current context immediately %s currentPQMode: %d, currentFmt: %d, currentSrc: %d color:%s component:%s control:%s", __FUNCTION__, tr181ParamName.c_str(), currentPQMode, currentFmt, currentSrc, localInfo.color.c_str(),localInfo.component.c_str(),localInfo.control.c_str());

            valueVectors_t currentOnly = values;
            currentOnly.sourceValues = { static_cast<int>(currentSrc) };
            currentOnly.formatValues = { static_cast<int>(currentFmt) };
            currentOnly.pqmodeValues = { static_cast<int>(currentPQMode) };

            ret = updateAVoutputTVParamImplementation(
                action, tr181ParamName,
                pqParamIndex, level,
                currentOnly);

            if ( values.sourceValues.size() == 1 && values.pqmodeValues.size() == 1 && values.formatValues.size() == 1 ) {
                // If only one context, return after processing current.
                return ret;
            }

            paramIndex_t skipIndex = {};
            skipIndex.sourceIndex = static_cast<uint8_t>(currentSrc);
            skipIndex.pqmodeIndex = static_cast<uint8_t>(currentPQMode);
            skipIndex.formatIndex = static_cast<uint8_t>(currentFmt);
            skipTuples.push_back(skipIndex);
        }

        // Queue request for async processing using original values; skip only the current tuple.
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            paramUpdateQueue.push(
                [this, action, tr181ParamName, pqParamIndex, level, values, skipTuples]() {
                    updateAVoutputTVParamImplementation(
                        action, tr181ParamName,
                        pqParamIndex, level,
                        values,
                        skipTuples);
                });
        }

        queueCondition.notify_one();

        LOGINFO("Exit : %s\n", __FUNCTION__);

        return ret;
    }

    int AVOutputTV::updateAVoutputTVParamImplementation(
        const std::string& action,
        const std::string& tr181ParamName,
        tvPQParameterIndex_t pqParamIndex,
        int level,
        const valueVectors_t& values,
        const std::vector<paramIndex_t>& skipTuples)
    {
        LOGINFO("Entry : %s param:%s skipCount:%zu\n",
            __FUNCTION__, tr181ParamName.c_str(), skipTuples.size());
        // Coverity fix: Initialize struct to zero to prevent uninitialized field usage
        // This ensures all 7 uint8_t fields start with defined values
        paramIndex_t paramIndex = {};
        int ret = 0;

        bool sync = (action == "sync");
        bool reset = (action == "reset");
        bool set   = (action == "set");


            for( int sourceType: values.sourceValues ) {
                paramIndex.sourceIndex = sourceType;
                for( int modeType : values.pqmodeValues ) {
                    paramIndex.pqmodeIndex = modeType;
                    for( int formatType : values.formatValues ) {
                        bool shouldSkip = std::any_of(skipTuples.begin(), skipTuples.end(),
                            [sourceType, modeType, formatType](const paramIndex_t& skipTuple) {
                                return sourceType == skipTuple.sourceIndex &&
                                       modeType == skipTuple.pqmodeIndex &&
                                       formatType == skipTuple.formatIndex;
                            });

                        if (shouldSkip) {
                            continue;
                        }

                        paramIndex.formatIndex = formatType;

                        switch(pqParamIndex) {
                            case PQ_PARAM_BRIGHTNESS:
                            case PQ_PARAM_CONTRAST:
                            case PQ_PARAM_BACKLIGHT:
                            case PQ_PARAM_SATURATION:
                            case PQ_PARAM_SHARPNESS:
                            case PQ_PARAM_HUE:
                            case PQ_PARAM_COLOR_TEMPERATURE:
                            case PQ_PARAM_DIMMINGMODE:
                            case PQ_PARAM_LOWLATENCY_STATE:
                            case PQ_PARAM_DOLBY_MODE:
                                if(reset) {
                                    ret |= updateAVoutputTVParamToHAL(tr181ParamName,paramIndex,0,false);
                                }
                                if(sync || reset) {
                                    int value=0;
                                    if(getLocalparam(tr181ParamName,paramIndex,value,pqParamIndex,sync)) {
                                        continue;
                                    }
                                    level=value;
                                }
                                if(set) {
                                    ret |= updateAVoutputTVParamToHAL(tr181ParamName,paramIndex,level,true);
                                }
                                break;
                            default:
                                break;
                        }
                        switch(pqParamIndex) {
                            case PQ_PARAM_BRIGHTNESS:
                                ret |= SaveBrightness((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_CONTRAST:
                                ret |= SaveContrast((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_SHARPNESS:
                                ret |= SaveSharpness((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_HUE:
                                ret |= SaveHue((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_SATURATION:
                                ret |= SaveSaturation((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_COLOR_TEMPERATURE:
                                ret |= SaveColorTemperature((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvColorTemp_t)level);
                                break;
                            case PQ_PARAM_BACKLIGHT:
                                ret |= SaveBacklight((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_DIMMINGMODE:
                                ret |= SaveTVDimmingMode((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDimmingMode_t)level);
                                break;
                            case PQ_PARAM_LOWLATENCY_STATE:
                                ret |= SaveLowLatencyState((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                                break;
                            case PQ_PARAM_DOLBY_MODE:
                                 ret |= SaveTVDolbyVisionMode((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDolbyMode_t)level);
                                 break;

                            case PQ_PARAM_ASPECT_RATIO:
                                 ret |= SaveAspectRatio((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDisplayMode_t)level);
                                 break;
                             
                            case PQ_PARAM_CMS_SATURATION_RED:                
                            case PQ_PARAM_CMS_SATURATION_BLUE:        
                            case PQ_PARAM_CMS_SATURATION_GREEN:          
                            case PQ_PARAM_CMS_SATURATION_YELLOW:         
                            case PQ_PARAM_CMS_SATURATION_CYAN:         
                            case PQ_PARAM_CMS_SATURATION_MAGENTA:        
                            case PQ_PARAM_CMS_HUE_RED:        
                            case PQ_PARAM_CMS_HUE_BLUE:                  
                            case PQ_PARAM_CMS_HUE_GREEN:                 
                            case PQ_PARAM_CMS_HUE_YELLOW:                
                            case PQ_PARAM_CMS_HUE_CYAN:                
                            case PQ_PARAM_CMS_HUE_MAGENTA:               
                            case PQ_PARAM_CMS_LUMA_RED:               
                            case PQ_PARAM_CMS_LUMA_BLUE:                 
                            case PQ_PARAM_CMS_LUMA_GREEN:
                            case PQ_PARAM_CMS_LUMA_YELLOW:               
                            case PQ_PARAM_CMS_LUMA_CYAN:               
                            case PQ_PARAM_CMS_LUMA_MAGENTA:
                            {
                                for( int componentType : values.componentValues ) {
                                    paramIndex.componentIndex = componentType;
                                    for( int colorType : values.colorValues ) {
                                        paramIndex.colorIndex = colorType;                     
                                        if(reset) {
                                            ret |= updateAVoutputTVParamToHAL(tr181ParamName,paramIndex,0,false);
		                		        }
                                        if(sync || reset) {
                                            int value=0;
                                            tvPQParameterIndex_t pqIndex;
                                            if ( convertCMSParamToPQEnum(getCMSComponentStringFromEnum((tvComponentType_t)paramIndex.componentIndex),getCMSColorStringFromEnum((tvDataComponentColor_t)paramIndex.colorIndex),pqIndex) != 0 )
                                            {
                                                LOGERR("%s:convertCMSParamToPQEnum failed color : %d component : %d \n",__FUNCTION__,paramIndex.colorIndex,paramIndex.componentIndex);
                                                return -1;
                                            }
                                            if(getLocalparam(tr181ParamName,paramIndex,value,pqIndex,sync)) {
					                            continue;
			                                }
                                            level=value;
                                        }
                                        ret |= SaveCMS((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvComponentType_t)paramIndex.componentIndex,(tvDataComponentColor_t)paramIndex.colorIndex,level);

                                        if(set) {
                                            ret |= updateAVoutputTVParamToHAL(tr181ParamName,paramIndex,level,true);
                                        }
                                    }
                                }
                                break;
                            }
                            case PQ_PARAM_WB_GAIN_RED:
                            case PQ_PARAM_WB_GAIN_GREEN:
                            case PQ_PARAM_WB_GAIN_BLUE:
                            case PQ_PARAM_WB_OFFSET_RED:
                            case PQ_PARAM_WB_OFFSET_GREEN:
                            case PQ_PARAM_WB_OFFSET_BLUE:
                            {
                               for( int colorType : values.colorValues ) {
                                   paramIndex.colorIndex = colorType;
                                   for( int controlType : values.controlValues ) {
                                        paramIndex.controlIndex = controlType;
                                        if(reset) {
                                            ret |= updateAVoutputTVParamToHAL(tr181ParamName,paramIndex,0,false);
		                	            }
                                        if(sync || reset) {
                                            int value=0;
                                            if(getLocalparam(tr181ParamName,paramIndex,value,pqParamIndex,sync)) {
					                            continue;
			                                }
                                            level=value;
                                        }
                                         /* tvRGBType_t rgbIndex;
                                            if ( convertWBParamToRGBEnum(getWBColorStringFromEnum((tvWBColor_t)(paramIndex.colorIndex)),getWBControlStringFromEnum((tvWBControl_t)(paramIndex.controlIndex)),rgbIndex) != 0 )
                                            {
                                                LOGERR("%s:convertWBParamToRGBEnum failed Color : %d Control : %d  \n",__FUNCTION__,paramIndex.colorIndex,paramIndex.controlIndex);
                                                return -1;  
                                            }*/
                                        ret |= SaveCustom2PointWhiteBalance((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvWBColor_t)paramIndex.colorIndex,(tvWBControl_t)paramIndex.controlIndex,level);

                                        if(set) {
                                            ret |= updateAVoutputTVParamToHAL(tr181ParamName,paramIndex,level,true);
                                        }   
                                }
                            }
                                break;
                            }
                            case PQ_PARAM_LOCALDIMMING_LEVEL:
                             {
                                if(sync) {
                                    int value=0;
                                    // Coverity fix: Check return value to ensure value is properly initialized
                                    // The function returns int (-1 on error, 0 on success), validate before use
                                    if (getLocalparam(tr181ParamName,paramIndex,value,pqParamIndex,sync) != 0) {
                                        LOGERR("%s: getLocalparam failed for LOCALDIMMING_LEVEL\n", __FUNCTION__);
                                    }
                                    level=value;
                                }
                                ret |= SaveTVDimmingMode((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDimmingMode_t)level);
                                break;
                            }
                            case PQ_PARAM_CMS:
                            case PQ_PARAM_LDIM:
                            default:
                                break;
                        }
                    }
                }
           }

        LOGINFO("Exit : %s\n",__FUNCTION__);
        return ret;
    }
    void AVOutputTV::syncCMSParamsV2() {
        JsonObject parameters;

        // Set default values to "none" to indicate all contexts (global sync)
        parameters["pictureMode"] = "none";
        parameters["videoSource"] = "none";
        parameters["videoFormat"] = "none";

        // Use "Global" to trigger syncing for all CMS components and colors
        parameters["color"] = "Global";
        parameters["component"] = "Global";

        // Dummy PQ index; unused for CMS sync but required by function signature
        tvPQParameterIndex_t dummyPQIndex = PQ_PARAM_CMS_SATURATION_RED;

        int result = updateAVoutputTVParamV2("sync", "CMS", parameters, dummyPQIndex, 0);
        if (result == 0) {
            LOGINFO("%s: CMS sync completed successfully", __FUNCTION__);
        } else {
            LOGERR("%s: CMS sync encountered errors", __FUNCTION__);
        }
    }

    void AVOutputTV::populateWBStringListsFromCaps() {
        m_wbColorList.clear();
        m_wbControlList.clear();
        m_wbColorTempList.clear();

        if (m_wbColorArr && m_numWBColor > 0) {
            for (size_t i = 0; i < m_numWBColor; ++i) {
                m_wbColorList.push_back(getWBColorStringFromEnum(m_wbColorArr[i]));
            }
        }

        if (m_wbControlArr && m_numWBControl > 0) {
            for (size_t i = 0; i < m_numWBControl; ++i) {
                m_wbControlList.push_back(getWBControlStringFromEnum(m_wbControlArr[i]));
            }
        }

        if (m_wbColorTempArr && m_numWBColorTemp > 0) {
            for (size_t i = 0; i < m_numWBColorTemp; ++i) {
                std::string tempStr;
                getColorTempStringFromEnum(static_cast<int>(m_wbColorTempArr[i]), tempStr);
                m_wbColorTempList.push_back(tempStr);
            }
        }

        LOGINFO("WhiteBalance Capabilities parsed: Colors=%zu, Controls=%zu, ColorTemps=%zu",
            m_wbColorList.size(), m_wbControlList.size(), m_wbColorTempList.size());
    }

    void AVOutputTV::syncWBParamsV2()
    {
        JsonObject parameters;

        // Default to "none" for all contexts to signal a global sync across all modes
        parameters["pictureMode"] = "none";
        parameters["videoSource"] = "none";
        parameters["videoFormat"] = "none";

        // Use "Global" to indicate sync for all colorTemps, controls, and colors
        parameters["colorTemperature"] = "Global";
        parameters["control"] = "Global";
        parameters["color"] = "Global";

        // Dummy PQ index; not used inside updateAVoutputTVParamV2() for bulk sync
        tvPQParameterIndex_t dummyPQIndex = PQ_PARAM_WB_GAIN_RED;

        int result = updateAVoutputTVParamV2("sync", "WhiteBalance", parameters, dummyPQIndex, 0);
        if (result == 0) {
            LOGINFO("%s: WhiteBalance sync completed successfully", __FUNCTION__);
        } else {
            LOGERR("%s: WhiteBalance sync encountered errors", __FUNCTION__);
        }
    }

    tvError_t AVOutputTV::syncAvoutputTVParamsToHAL(std::string pqmode, std::string source, std::string format)
    {
        int level = {0};
        capDetails_t info;
        info.pqmode = pqmode;
        info.source = source;
        info.format = format;

        JsonObject paramJson;
        paramJson["pictureMode"] = info.pqmode;
        paramJson["videoSource"] = info.source;
        paramJson["videoFormat"] = info.format;
        LOGINFO("Entry %s : pqmode : %s source : %s format : %s\n", __FUNCTION__, pqmode.c_str(), source.c_str(), format.c_str());

        //PictureMode
        m_pictureModeStatus = GetTVPictureModeCaps(&m_pictureModes, &m_numPictureModes, &m_pictureModeCaps);

        // Brightness
        m_brightnessStatus = GetBrightnessCaps(&m_maxBrightness, &m_brightnessCaps);
        LOGINFO("GetBrightnessCaps returned status: %d, max: %d", m_brightnessStatus, m_maxBrightness);
        if (m_brightnessStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "Brightness", info, PQ_PARAM_BRIGHTNESS, level);
        } else {
            updateAVoutputTVParamV2("sync", "Brightness", paramJson, PQ_PARAM_BRIGHTNESS,level);
        }

        // Contrast
        m_contrastStatus = GetContrastCaps(&m_maxContrast, &m_contrastCaps);
        LOGINFO("GetContrastCaps returned status: %d, max: %d", m_contrastStatus, m_maxContrast);
        if (m_contrastStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "Contrast", info, PQ_PARAM_CONTRAST, level);
        } else {
            updateAVoutputTVParamV2("sync", "Contrast", paramJson, PQ_PARAM_CONTRAST,level);
        }

        // Sharpness
        m_sharpnessStatus = GetSharpnessCaps(&m_maxSharpness, &m_sharpnessCaps);
        LOGINFO("GetSharpnessCaps returned status: %d, max: %d", m_sharpnessStatus, m_maxSharpness);
        if (m_sharpnessStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "Sharpness", info, PQ_PARAM_SHARPNESS, level);
        } else {
            updateAVoutputTVParamV2("sync", "Sharpness", paramJson, PQ_PARAM_SHARPNESS, level);
        }

        // Saturation
        m_saturationStatus = GetSaturationCaps(&m_maxSaturation, &m_saturationCaps);
        LOGINFO("GetSaturationCaps returned status: %d, max: %d", m_saturationStatus, m_maxSaturation);
        if (m_saturationStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "Saturation", info, PQ_PARAM_SATURATION, level);
        } else {
            updateAVoutputTVParamV2("sync", "Saturation", paramJson, PQ_PARAM_SATURATION,level);
        }

        // Hue
        m_hueStatus = GetHueCaps(&m_maxHue, &m_hueCaps);
        LOGINFO("GetHueCaps returned status: %d, max: %d", m_hueStatus, m_maxHue);
        if (m_hueStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "Hue", info, PQ_PARAM_HUE, level);
        } else {
            updateAVoutputTVParamV2("sync", "Hue", paramJson, PQ_PARAM_HUE, level);
        }

        // ColorTemperature
        m_colorTempStatus = GetColorTemperatureCaps(&m_colortemp, &m_numColortemp, &m_colortempCaps);
        LOGINFO("GetColorTemperatureCaps returned status: %d, numColortemp: %d", m_colorTempStatus, m_numColortemp);
        if (m_colorTempStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "ColorTemp", info, PQ_PARAM_COLOR_TEMPERATURE, level);
        } else {
            updateAVoutputTVParamV2("sync", "ColorTemp", paramJson, PQ_PARAM_COLOR_TEMPERATURE,level);
        }

        // DimmingMode
        m_dimmingModeStatus = GetTVDimmingModeCaps(&m_dimmingModes, &m_numdimmingModes, &m_dimmingModeCaps);
        LOGINFO("GetTVDimmingModeCaps returned status: %d, numdimmingModes: %d", m_dimmingModeStatus, m_numdimmingModes);
        if (m_dimmingModeStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "DimmingMode", info, PQ_PARAM_DIMMINGMODE, level);
        } else {
            updateAVoutputTVParamV2("sync", "DimmingMode", paramJson, PQ_PARAM_DIMMINGMODE,level);
        }

        // Backlight
        LOGINFO("Calling GetBacklightCaps...");
        m_backlightStatus = GetBacklightCaps(&m_maxBacklight, &m_backlightCaps);
        LOGINFO("GetBacklightCaps returned status: %d, maxBacklight: %d", m_backlightStatus, m_maxBacklight);

        if (m_backlightStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "Backlight", info, PQ_PARAM_BACKLIGHT, level);
        } else {
            updateAVoutputTVParamV2("sync", "Backlight", paramJson, PQ_PARAM_BACKLIGHT, level);
        }

        syncWBParams();

        //Ambient Bakclight Mode
        m_backlightModeStatus = GetBacklightModeCaps(&m_backlightModes, &m_numBacklightModes, &m_backlightModeCaps);
        if (m_backlightModeStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            initializeBacklightMode();
        } else {
            updateAVoutputTVParamV2("sync", "BacklightMode", paramJson, PQ_PARAM_BACKLIGHT_MODE, level);
        }

        //AspectRatio
        m_aspectRatioStatus = GetAspectRatioCaps(&m_aspectRatio, &m_numAspectRatio, &m_aspectRatioCaps);
        if (m_aspectRatioStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            if (initializeAspectRatio() == tvERROR_NONE) {
                updateAVoutputTVParam("set", "ZoomMode", info, PQ_PARAM_ASPECT_RATIO, m_videoZoomMode);
            }
        } else {
            updateAVoutputTVParamV2("sync", "ZoomMode", paramJson, PQ_PARAM_ASPECT_RATIO, level);

            //Update m_videoZoomMode for HDMI state/mode change events
            std::string outMode;
            JsonObject param;
            if (getEnumPQParamString(param, "ZoomMode", PQ_PARAM_ASPECT_RATIO, zoomModeReverseMap, outMode))
            {
                auto it = zoomModeMap.find(outMode);
                if (it == zoomModeMap.end())
                {
                    LOGWARN("Invalid ZoomMode value: %s. Init m_videoZoomMode to tvDisplayMode_AUTO \n", outMode.c_str());
                    m_videoZoomMode = tvDisplayMode_AUTO;
                }
                else
                {
                    m_videoZoomMode = it->second;
                    LOGINFO("m_videoZoomMode initialized to %d\n", m_videoZoomMode);
                }
            }
        }

        //LowLatencyState
        m_lowLatencyStateStatus = GetLowLatencyStateCaps(&m_maxlowLatencyState, &m_lowLatencyStateCaps);
        if (m_lowLatencyStateStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            updateAVoutputTVParam("sync", "LowLatencyState", info, PQ_PARAM_LOWLATENCY_STATE, level);
        } else {
            updateAVoutputTVParamV2("sync", "LowLatencyState", paramJson, PQ_PARAM_LOWLATENCY_STATE, level);
        }
        // PrecisionDetail
        m_precisionDetailStatus = GetPrecisionDetailCaps(&m_maxPrecisionDetail, &m_precisionDetailCaps);
        if (m_precisionDetailStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "PrecisionDetail", paramJson, PQ_PARAM_PRECISION_DETAIL, level);
        }

        // LocalContrastEnhancement
        m_localContrastEnhancementStatus = GetLocalContrastEnhancementCaps(&m_maxLocalContrastEnhancement, &m_localContrastEnhancementCaps);
        if (m_localContrastEnhancementStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "LocalContrastEnhancement", paramJson, PQ_PARAM_LOCAL_CONTRAST_ENHANCEMENT, level);
        }

        // MPEGNoiseReduction
        m_MPEGNoiseReductionStatus = GetMPEGNoiseReductionCaps(&m_maxMPEGNoiseReduction, &m_MPEGNoiseReductionCaps);
        if (m_MPEGNoiseReductionStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "MPEGNoiseReduction", paramJson, PQ_PARAM_MPEG_NOISE_REDUCTION, level);
        }

        // DigitalNoiseReduction
        m_digitalNoiseReductionStatus = GetDigitalNoiseReductionCaps(&m_maxDigitalNoiseReduction, &m_digitalNoiseReductionCaps);
        if (m_digitalNoiseReductionStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "DigitalNoiseReduction", paramJson, PQ_PARAM_DIGITAL_NOISE_REDUCTION, level);
        }

        // AISuperResolution
        m_AISuperResolutionStatus = GetAISuperResolutionCaps(&m_maxAISuperResolution, &m_AISuperResolutionCaps);
        if (m_AISuperResolutionStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "AISuperResolution", paramJson, PQ_PARAM_AI_SUPER_RESOLUTION,level);
        }

        // MEMC
        m_MEMCStatus = GetMEMCCaps(&m_maxMEMC, &m_MEMCCaps);
        if (m_MEMCStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "MEMC", paramJson, PQ_PARAM_MEMC, level);
        }

        //SDRGamma
        m_sdrGammaModeStatus = GetSdrGammaCaps(&m_sdrGammaModes, &m_numsdrGammaModes, &m_sdrGammaModeCaps);
        if (m_sdrGammaModeStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "SDRGamma", paramJson, PQ_PARAM_SDR_GAMMA, level);
        }

         // dimmingLevel
        m_dimmingLevelStatus = GetBacklightDimmingLevelCaps(&m_maxDimmingLevel, &m_dimmingLevelCaps);
        if (m_dimmingLevelStatus == tvERROR_NONE) {
            updateAVoutputTVParamV2("sync", "DimmingLevel", paramJson, PQ_PARAM_BACKLIGHT_DIMMINGLEVEL, level);
        }

        m_cmsStatus = GetCMSCaps(&m_maxCmsHue, &m_maxCmsSaturation, &m_maxCmsLuma,
                                &m_cmsColorArr, &m_cmsComponentArr,
                                &m_numColor, &m_numComponent, &m_cmsCaps);
        if (m_cmsStatus == tvERROR_NONE) {
            for (size_t i = 0; i < m_numColor; i++) {
                std::string colorStr = getCMSColorStringFromEnum(m_cmsColorArr[i]);
                m_cmsColorList.push_back(colorStr);
            }
            for (size_t i = 0; i < m_numComponent; i++) {
                std::string componentStr = getCMSComponentStringFromEnum(m_cmsComponentArr[i]);
                m_cmsComponentList.push_back(componentStr);
            }
            syncCMSParamsV2();
        }
        if(m_cmsStatus == tvERROR_OPERATION_NOT_SUPPORTED)
        {
            syncCMSParams();
        }

        m_wbStatus = Get2PointWBCaps(
                                    &m_minWBGain, &m_minWBOffset,
                                    &m_maxWBGain, &m_maxWBOffset,
                                    &m_wbColorArr,
                                    &m_wbColorTempArr,
                                    &m_wbControlArr,
                                    &m_numWBColorTemp,
                                    &m_numWBColor,
                                    &m_numWBControl,
                                    &m_wbContextCaps);
        if (m_wbStatus == tvERROR_NONE) {
            populateWBStringListsFromCaps();
            syncWBParamsV2();
        }

        if(m_wbStatus == tvERROR_OPERATION_NOT_SUPPORTED)
        {
            syncWBParams();
        }

        if(m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED)
        {
            // HDRMode
            if (!updateAVoutputTVParam("sync", "HDRMode", info, PQ_PARAM_DOLBY_MODE, level))
            {
                LOGINFO("HDRMode Successfully Synced to Drive Cache\n");
            }
            else
            {
                LOGERR("HDRMode Sync to cache Failed !!!\n");
            }

            // Dolby Vision Mode
            info.format = "DV"; // Sync only for Dolby
            updateAVoutputTVParam("sync", "DolbyVisionMode", info, PQ_PARAM_DOLBY_MODE, level);
        }

        LOGINFO("Exit %s : pqmode : %s source : %s format : %s\n", __FUNCTION__, pqmode.c_str(), source.c_str(), format.c_str());
        return tvERROR_NONE;
    }
    int AVOutputTV::syncAvoutputTVPQModeParamsToHALV2(std::string pqmode, std::string source, std::string format)
    {
        tr181ErrorCode_t err = tr181Success;
        TR181_ParamData_t param = {0};
        bool contextSynced = false;

        // Treat "none" as "Global"
        if (source == "none")
            source = "Global";
        if (format == "none")
            format = "Global";

        // Handle "Current" source/format substitution
        if (source == "Current" || format == "Current") {
            tvVideoSrcType_t currentSrc = VIDEO_SOURCE_IP;
            tvVideoFormatType_t currentFmt = VIDEO_FORMAT_SDR;
            GetCurrentVideoSource(&currentSrc);
            GetCurrentVideoFormat(&currentFmt);
            if (currentFmt == VIDEO_FORMAT_NONE)
                currentFmt = VIDEO_FORMAT_SDR;

            if (source == "Current")
                source = convertSourceIndexToStringV2(currentSrc);
            if (format == "Current")
                format = convertVideoFormatToStringV2(currentFmt);
        }
        if (m_pictureModeStatus == tvERROR_NONE)
        {
            for (size_t i = 0; i < m_pictureModeCaps->num_contexts; ++i) {
                const tvConfigContext_t& ctx = m_pictureModeCaps->contexts[i];

                std::string sourceStr = convertSourceIndexToStringV2(ctx.videoSrcType);
                std::string formatStr = convertVideoFormatToStringV2(ctx.videoFormatType);

                // Filter by provided source/format
                if (source != "Global" && source != sourceStr)
                    continue;
                if (format != "Global" && format != formatStr)
                    continue;

                std::string tr181Param = std::string(AVOUTPUT_V2_SOURCE_PICTUREMODE_STRING_RFC_PARAM) +
                                        "." + sourceStr + ".Format." + formatStr + ".PictureModeString";

                err = getLocalParam(rfc_caller_id, tr181Param.c_str(), &param);
                if (err != tr181Success) {
                    LOGWARN("Failed to getLocalParam for %s\n", tr181Param.c_str());
                    continue;
                }

                std::string modeStr = param.value;
                int modeIndex = -1;
                initializeReverseMaps();
                auto it = pqModeReverseMap.find(modeStr);
                if (it != pqModeReverseMap.end()) {
                    modeIndex = static_cast<int>(it->second);
                } else {
                    LOGWARN("Mode string %s not found in pqModeReverseMap", modeStr.c_str());
                    continue;
                }

                tvError_t tv_err = SaveSourcePictureMode(ctx.videoSrcType, ctx.videoFormatType, modeIndex);
                if (tv_err != tvERROR_NONE) {
                    LOGWARN("Failed SaveSourcePictureMode for %s / %s : %d \n", sourceStr.c_str(), formatStr.c_str(),modeIndex);
                    continue;
                }

                contextSynced = true;
            }

            if (!contextSynced) {
                LOGWARN("No matching context synced for pqmode=%s source=%s format=%s\n",
                        pqmode.c_str(), source.c_str(), format.c_str());
                return -1;
            }
            return 0;
        }
        return -1;
    }

    int AVOutputTV::syncAvoutputTVPQModeParamsToHAL(std::string pqmode, std::string source, std::string format)
    {
        if (m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED)
        {
            capDetails_t inputInfo;
            valueVectors_t valueVectors;
            tr181ErrorCode_t err = tr181Success;
            TR181_ParamData_t param = {0};
            int ret = 0;

            // Coverity fix: Use std::move() since parameters are passed by value and not reused
            inputInfo.pqmode = std::move(pqmode);
            inputInfo.source = std::move(source);
            inputInfo.format = std::move(format);

            ret = getSaveConfig("PictureMode", inputInfo, valueVectors);

            if (ret == 0 ) {
                for (int source : valueVectors.sourceValues ) {
                    tvVideoSrcType_t sourceType = (tvVideoSrcType_t)source;
                    for (int format : valueVectors.formatValues ) {
                        tvVideoFormatType_t formatType = (tvVideoFormatType_t)format;
                        std::string tr181_param_name = "";
                        tr181_param_name += std::string(AVOUTPUT_SOURCE_PICTUREMODE_STRING_RFC_PARAM);
                        tr181_param_name += "."+convertSourceIndexToString(sourceType)+"."+"Format."+
                                            convertVideoFormatToString(formatType)+"."+"PictureModeString";

                        err = getLocalParam(rfc_caller_id, tr181_param_name.c_str(), &param);
                        if ( tr181Success == err ) {
                            std::string local = param.value;
                            int pqmodeindex = (int)getPictureModeIndex(local);

                            tvError_t tv_err = SaveSourcePictureMode(sourceType, formatType, pqmodeindex);
                            if (tv_err != tvERROR_NONE) {
                                LOGWARN("failed to SaveSourcePictureMode \n");
                                return -1;
                            }
                        }
                        else {
                            LOGWARN("Failed to get the getLocalParam \n");
                            return -1;
                        }
                    }
                }
            }
            return ret;
        }
        else
        {
            return syncAvoutputTVPQModeParamsToHALV2(pqmode,source,format);
        }
   }

    uint32_t AVOutputTV::generateStorageIdentifier(std::string &key, std::string forParam, paramIndex_t info)
    {
        key+=std::string(AVOUTPUT_GENERIC_STRING_RFC_PARAM);
        key+=STRING_SOURCE+convertSourceIndexToString(info.sourceIndex)+std::string(".")+STRING_PICMODE+convertPictureIndexToString(info.pqmodeIndex)+std::string(".")+std::string(STRING_FORMAT)+convertVideoFormatToString(info.formatIndex)+std::string(".")+forParam;
        return tvERROR_NONE;
    }

    uint32_t AVOutputTV::generateStorageIdentifierCMS(std::string &key, std::string forParam, paramIndex_t info)
    {
        key+=std::string(AVOUTPUT_GENERIC_STRING_RFC_PARAM);
        key+=STRING_SOURCE+convertSourceIndexToString(info.sourceIndex)+std::string(".")+STRING_PICMODE+convertPictureIndexToString(info.pqmodeIndex)+std::string(".")+std::string(STRING_FORMAT)+convertVideoFormatToString(info.formatIndex)+std::string(".")+STRING_COLOR+getCMSColorStringFromEnum((tvDataComponentColor_t)info.colorIndex)+std::string(".")+STRING_COMPONENT+getCMSComponentStringFromEnum((tvComponentType_t)info.componentIndex)+std::string(".")+forParam;
        return tvERROR_NONE;
    }

    uint32_t AVOutputTV::generateStorageIdentifierWB(std::string &key, std::string forParam, paramIndex_t info)
    {
        key+=std::string(AVOUTPUT_GENERIC_STRING_RFC_PARAM);
        key+=STRING_SOURCE+convertSourceIndexToString(info.sourceIndex)+std::string(".")+STRING_PICMODE+convertPictureIndexToString(info.pqmodeIndex)+std::string(".")+std::string(STRING_FORMAT)+convertVideoFormatToString(info.formatIndex)+std::string(".")+STRING_COLOR+getWBColorStringFromEnum((tvWBColor_t)info.colorIndex)+std::string(".")+STRING_CONTROL+getWBControlStringFromEnum((tvWBControl_t)info.controlIndex)+std::string(".")+forParam;
        return tvERROR_NONE;
    }

    uint32_t AVOutputTV::generateStorageIdentifierWBV2(std::string &key, std::string forParam, paramIndex_t info)
    {
        key += std::string(AVOUTPUT_GENERIC_STRING_RFC_PARAM);
        key += STRING_SOURCE + convertSourceIndexToStringV2(info.sourceIndex) + ".";
        key += STRING_PICMODE + convertPictureIndexToStringV2(info.pqmodeIndex) + ".";
        key += STRING_FORMAT + convertVideoFormatToStringV2(info.formatIndex) + ".";

        std::string colorTempStr;
        getColorTempStringFromEnum(info.colorTempIndex, colorTempStr);
        key += std::string(STRING_COLORTEMPERATURE) + colorTempStr + ".";

        key += STRING_COLOR + getWBColorStringFromEnum((tvWBColor_t)info.colorIndex) + ".";
        key += STRING_CONTROL + getWBControlStringFromEnum((tvWBControl_t)info.controlIndex) + ".";
        key += forParam;

        return tvERROR_NONE;
    }

    uint32_t AVOutputTV::generateStorageIdentifierDirty(std::string &key, std::string forParam,uint32_t contentFormat, int pqmode)
    {
        key+=std::string(AVOUTPUT_GENERIC_STRING_RFC_PARAM);
        key+=STRING_PICMODE+std::to_string(pqmode)+std::string(".")+std::string(STRING_FORMAT)+std::to_string(contentFormat);
        CREATE_DIRTY(key)+=forParam;

        return tvERROR_NONE;
    }

    std::string AVOutputTV::getErrorString (tvError_t eReturn)
    {
        switch (eReturn) {
            case tvERROR_NONE:
                return "API SUCCESS";
            case tvERROR_GENERAL:
                return "API FAILED";
            case tvERROR_OPERATION_NOT_SUPPORTED:
                return "OPERATION NOT SUPPORTED ERROR";
            case tvERROR_INVALID_PARAM:
                return "INVALID PARAM ERROR";
            case tvERROR_INVALID_STATE:
                return "INVALID STATE ERROR";
         }
         return "UNKNOWN ERROR";
    }

    int AVOutputTV::getSaveConfig(const std::string& param, const capDetails_t& capInfo, valueVectors_t &values)
    {
        LOGINFO("Entry : %s pqmode : %s source :%s format :%s component : %s color : %s control:%s\n",__FUNCTION__,capInfo.pqmode.c_str(),capInfo.source.c_str(),capInfo.format.c_str(),capInfo.component.c_str(),capInfo.color.c_str(),capInfo.control.c_str());

        int ret = 0;

        capDetails_t localCapInfo = capInfo;
        if (getAvailableCapabilityModes(localCapInfo) != 0) {
            LOGERR("%s: failed to get picture/source/format mode capability \n", __FUNCTION__);
            return -1;
        }
        //pqmode
        char *modeString = strdup(localCapInfo.pqmode.c_str());
        char *token = NULL;
        while ((token = strtok_r(modeString,",",&modeString))) {
            std::string local = token;
            values.pqmodeValues.push_back(getPictureModeIndex(local));
        }
        //source
        char *sourceString = strdup(localCapInfo.source.c_str());
        char *sourceToken = NULL;
        while ((sourceToken = strtok_r(sourceString,",",&sourceString))) {
            std::string local = sourceToken;
            if( local == "All") continue;
            values.sourceValues.push_back(getSourceIndex(local));
        }
        //3)check format
        char *formatString = strdup(localCapInfo.format.c_str());
        char *formatToken = NULL;
        while ((formatToken = strtok_r(formatString,",",&formatString))) {
            std::string local = formatToken;
            values.formatValues.push_back(getFormatIndex(local));
        }

        if( param.compare("CMS") == 0 )
        {
            //Check Color
            char *colorString = strdup(localCapInfo.color.c_str());
            char *colorToken = NULL;
            while ((colorToken = strtok_r(colorString,",",&colorString))) {
                std::string local = colorToken;
                tvDataComponentColor_t level = tvDataColor_NONE;
                if ( getCMSColorEnumFromString(local,level ) == -1 ) {
                    LOGERR("%s : GetColorEnumFromString Failed!!! ",__FUNCTION__);
                    return -1;
                }
                values.colorValues.push_back(level);
            }

            //Check Component
            char *componentString = strdup(localCapInfo.component.c_str());
            char *componentToken = NULL;
            while ((componentToken = strtok_r(componentString,",",&componentString))) {
                std::string local = componentToken;
                tvComponentType_t level;
                if ( getCMSComponentEnumFromString(local,level ) == -1 ) {
                    LOGERR("%s : GetComponentEnumFromString Failed!!! ",__FUNCTION__);
                    return -1;
                }
                values.componentValues.push_back(level);
            }
        }

        if( param.compare("WhiteBalance") == 0 )
        {
            //Check Color
            char *colorString = strdup(localCapInfo.color.c_str());
            char *colorToken = NULL;
            while ((colorToken = strtok_r(colorString,",",&colorString))) {
                std::string local = colorToken;
                tvWBColor_t level=tvWB_COLOR_RED;
                if ( getWBColorEnumFromString(local,level ) == -1 ) {
                    LOGERR("%s : GetWBColorEnumFromString Failed!!! ",__FUNCTION__);
                    return -1;
                }
                values.colorValues.push_back(level);
            }

            //Check Control
            char *controlString = strdup(localCapInfo.control.c_str());
            char *controlToken = NULL;
            while ((controlToken = strtok_r(controlString,",",&controlString))) {
                std::string local = controlToken;
                tvWBControl_t level=tvWB_CONTROL_GAIN;;
                if ( getWBControlEnumFromString(local,level ) == -1 ) {
                    LOGERR("%s : GetWBControlEnumFromString Failed!!! ",__FUNCTION__);
                    return -1;
                }
                values.controlValues.push_back(level);
            }
            
            /*
            //Check Color Temp
            char *colorTempString = strdup(capInfo.colorTemperature.c_str());
            char *colorTempToken = NULL;
            while ((colorTempToken = strtok_r(colorTempString,",",&colorTempString))) {
                std::string local = colorTempToken;
                tvColorTemp_t level;
                if ( getColorTempEnumFromString(local,level ) == -1 ) {
                    LOGERR("%s : GetColorTempEnumFromString Failed!!! ",__FUNCTION__);
                    return -1;
                }
                values.colorTempValues.push_back(level);
            }*/
        }

        LOGINFO("Exit : %s pqmode : %s source :%s format :%s ret:%d\n",__FUNCTION__,localCapInfo.pqmode.c_str(),localCapInfo.source.c_str(),localCapInfo.format.c_str(), ret);
        return ret;
    }

    int AVOutputTV::getLocalparam( std::string forParam,paramIndex_t indexInfo,int & value,tvPQParameterIndex_t pqParamIndex,bool sync)
    {
        string key;
        TR181_ParamData_t param={0};

        if (forParam.compare("CMS") == 0 && m_cmsStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            generateStorageIdentifierCMS(key, forParam, indexInfo);
        }
        else if (forParam.compare("WhiteBalance") == 0) {
            if (m_wbStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
                generateStorageIdentifierWB(key, forParam, indexInfo);
            } else {
                generateStorageIdentifierWBV2(key, forParam, indexInfo);
            }
        }
        else if (m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED) {
            generateStorageIdentifier(key, forParam, indexInfo);
        }
        else {
            generateStorageIdentifierV2(key, forParam, indexInfo);
        }

        if(key.empty()) {
            LOGERR("generateStorageIdentifier failed\n");
            return -1;
        }

        tr181ErrorCode_t err=getLocalParam(rfc_caller_id, key.c_str(), &param);

        if ( tr181Success == err ) {//Fetch new tr181format values
            if( forParam.compare("ColorTemp") == 0 ) {
                tvColorTemp_t parsed;
                if (getColorTempEnumFromString(param.value, parsed) == 0) {
                    value = parsed;
                }
                else {
                    value=tvColorTemp_STANDARD;
                }
                return 0;
            }
           else if( forParam.compare("DimmingMode") == 0 ) {
               if (strncmp(param.value, "Fixed", strlen(param.value))==0) {
                   value=tvDimmingMode_Fixed;
	           }
               else if (strncmp(param.value, "Local", strlen(param.value))==0) {
                   value=tvDimmingMode_Local;
	           }
               else if (strncmp(param.value, "Global", strlen(param.value))==0) {
                   value=tvDimmingMode_Global;
	           }
               return 0;
           }
           else if ( forParam.compare("BacklightMode") == 0 ) {
                if (strncmp(param.value, "Manual", strlen(param.value)) == 0) {
                    value = tvBacklightMode_MANUAL;
                }
                else if (strncmp(param.value, "Ambient", strlen(param.value)) == 0) {
                    value = tvBacklightMode_AMBIENT;
                }
                else if (strncmp(param.value, "Eco", strlen(param.value)) == 0) {
                    value = tvBacklightMode_ECO;
                }
                else {
                    value = tvBacklightMode_MANUAL; // Default fallback
                }
                return 0;
            }
           else if ( forParam.compare("DolbyVisionMode") == 0) {
               if (strncmp(param.value, "Dark", strlen(param.value)) == 0) {
                   value = tvDolbyMode_Dark;
               }
               else if(strncmp(param.value, "Game", strlen(param.value)) == 0) {
                   value = tvDolbyMode_Game;
               }
               else {
                   value = tvDolbyMode_Bright;
               }
               return 0;
           }
	       else if ( forParam.compare("HDRMode") == 0) {
               if (strncmp(param.value, "Dark", strlen(param.value)) == 0 && key.find("DV") != std::string::npos ) {
                   value = tvDolbyMode_Dark;
               }
               else if(strncmp(param.value, "Bright", strlen(param.value)) == 0 && key.find("DV") != std::string::npos ) {
                   value = tvDolbyMode_Bright;
               }
	           else if(strncmp(param.value, "Dark", strlen(param.value)) == 0 && key.find("HDR10") != std::string::npos ) {
                   value = tvHDR10Mode_Dark;
               }
	           else if(strncmp(param.value, "Bright", strlen(param.value)) == 0 && key.find("HDR10") != std::string::npos ) {
                   value = tvHDR10Mode_Bright;
               }
	           else if(strncmp(param.value, "Dark", strlen(param.value)) == 0 && key.find("HLG") != std::string::npos ) {
                   value = tvHLGMode_Dark;
               }
               else if(strncmp(param.value, "Bright", strlen(param.value)) == 0 && key.find("HLG") != std::string::npos ) {
                   value = tvHLGMode_Bright;
               }
               else {
                   value = tvDolbyMode_Game;
               }
               return 0;
           }
           else if (forParam.compare("SDRGamma") == 0) {
                if (strncmp(param.value, "1.8", strlen(param.value)) == 0) {
                    value = tvSdrGamma_1_8;
                }
                else if (strncmp(param.value, "1.9", strlen(param.value)) == 0) {
                    value = tvSdrGamma_1_9;
                }
                else if (strncmp(param.value, "2.0", strlen(param.value)) == 0) {
                    value = tvSdrGamma_2_0;
                }
                else if (strncmp(param.value, "2.1", strlen(param.value)) == 0) {
                    value = tvSdrGamma_2_1;
                }
                else if (strncmp(param.value, "2.2", strlen(param.value)) == 0) {
                    value = tvSdrGamma_2_2;
                }
                else if (strncmp(param.value, "2.3", strlen(param.value)) == 0) {
                    value = tvSdrGamma_2_3;
                }
                else if (strncmp(param.value, "2.4", strlen(param.value)) == 0) {
                    value = tvSdrGamma_2_4;
                }
                else if (strncmp(param.value, "BT.1886", strlen(param.value)) == 0) {
                    value = tvSdrGamma_BT_1886;
                }
                return 0;
            }
            else if (forParam.compare("ZoomMode") == 0) {
                if (strncmp(param.value, "TV 16X9 STRETCH", strlen(param.value)) == 0) {
                    value = tvDisplayMode_16x9;
                }
                else if (strncmp(param.value, "TV 4X3 PILLARBOX", strlen(param.value)) == 0) {
                    value = tvDisplayMode_4x3;
                }
                else if (strncmp(param.value, "TV NORMAL", strlen(param.value)) == 0) {
                    value = tvDisplayMode_NORMAL;
                }
                else if (strncmp(param.value, "TV DIRECT", strlen(param.value)) == 0) {
                    value = tvDisplayMode_DIRECT;
                }
                else if (strncmp(param.value, "TV AUTO", strlen(param.value)) == 0) {
                    value = tvDisplayMode_AUTO;
                }
                else if (strncmp(param.value, "TV ZOOM", strlen(param.value)) == 0) {
                    value = tvDisplayMode_ZOOM;
                }
                else if (strncmp(param.value, "TV FULL", strlen(param.value)) == 0) {
                    value = tvDisplayMode_FULL;
                }
                // Handle legacy formats without "TV" prefix
                else if (strncmp(param.value, "16:9", strlen(param.value)) == 0) {
                    value = tvDisplayMode_16x9;
                }
                else if (strncmp(param.value, "4:3", strlen(param.value)) == 0) {
                    value = tvDisplayMode_4x3;
                }
                else if (strncmp(param.value, "Normal", strlen(param.value)) == 0) {
                    value = tvDisplayMode_NORMAL;
                }
                else if (strncmp(param.value, "Full", strlen(param.value)) == 0) {
                    value = tvDisplayMode_FULL;
                }
                else {
                    LOGWARN("Unknown ZoomMode value '%s', defaulting to TV AUTO", param.value);
                    value = tvDisplayMode_AUTO;
                }
                return 0;
            }
           else {
               value=std::stoi(param.value);
               return 0;  
           }
        }
        else {// default value from DB
            if( sync ) {
                return 1;
            }
            if (forParam.compare("WhiteBalance") == 0) {
                if (m_wbStatus == tvERROR_NONE) {
                    GetDefault2PointWB((tvVideoSrcType_t)indexInfo.sourceIndex,
                                    indexInfo.pqmodeIndex,
                                    (tvVideoFormatType_t)indexInfo.formatIndex,
                                    static_cast<tvColorTemp_t>(indexInfo.colorTempIndex),
                                    static_cast<tvWBColor_t>(indexInfo.colorIndex),
                                    static_cast<tvWBControl_t>(indexInfo.controlIndex),
                                    &value);
                    return 0;
                }
            }
            GetDefaultPQParams(indexInfo.pqmodeIndex,(tvVideoSrcType_t)indexInfo.sourceIndex,(tvVideoFormatType_t)indexInfo.formatIndex,pqParamIndex,&value);

            LOGINFO("No localstore value for %s - pq.db default: %d\n",key.c_str(),value);
            return 0;
        }
    }

    tvDataComponentColor_t AVOutputTV::getComponentColorEnum(std::string colorName)
    {
        tvDataComponentColor_t CompColorEnum = tvDataColor_MAX;

        if(!colorName.compare("none")) {
            CompColorEnum = tvDataColor_NONE;
        }
        else if (!colorName.compare("red")) {
            CompColorEnum = tvDataColor_RED;
        }
        else if (!colorName.compare("green")) {
            CompColorEnum = tvDataColor_GREEN;
        }
        else if (!colorName.compare("blue")) {
            CompColorEnum = tvDataColor_BLUE;
        }
        else if (!colorName.compare("yellow")) {
            CompColorEnum = tvDataColor_YELLOW;
        }
        else if (!colorName.compare("cyan")) {
            CompColorEnum = tvDataColor_CYAN;
        }
        else if (!colorName.compare("magenta")) {
            CompColorEnum = tvDataColor_MAGENTA;
        }
        return CompColorEnum;
    }

    tvError_t AVOutputTV::getParamsCaps(const std::string& param, capVectors_t &vecInfo)
    {
        tvError_t ret = tvERROR_NONE;
        capDetails_t stringInfo;
    
        if( ReadCapablitiesFromConf( param, stringInfo) != 0 )
        {
            LOGERR( "%s: ReadCapablitiesFromConf Failed for param='%s'!!!\n",__FUNCTION__, param.c_str());
            return tvERROR_GENERAL;
        }
        else
        {
            spliltCapablities( vecInfo, stringInfo);
        }
        return ret;
    }

    void AVOutputTV::getDimmingModeStringFromEnum(int value, std::string &toStore)
    {
        const char *dimmingmode_string[] = {
                    [tvDimmingMode_Fixed] = "Fixed",
                    [tvDimmingMode_Local] = "Local",
                    [tvDimmingMode_Global] = "Global",
                };
        toStore.clear();
        toStore+=dimmingmode_string[value];
    }

    void AVOutputTV::getColorTempStringFromEnum(int value, std::string &toStore)
    {
        static const std::unordered_map<int, const char*> color_temp_string = {
            {tvColorTemp_STANDARD,        "Standard"},
            {tvColorTemp_WARM,            "Warm"},
            {tvColorTemp_COLD,            "Cold"},
            {tvColorTemp_USER,            "UserDefined"},
            {tvColorTemp_SUPERCOLD,       "Supercold"},
            {tvColorTemp_BOOST_STANDARD,  "BoostStandard"},
            {tvColorTemp_BOOST_WARM,      "BoostWarm"},
            {tvColorTemp_BOOST_COLD,      "BoostCold"},
            {tvColorTemp_BOOST_USER,      "BoostUserDefined"},
            {tvColorTemp_BOOST_SUPERCOLD, "BoostSupercold"}
        };
        toStore.clear();
        auto it = color_temp_string.find(value);
        if (it != color_temp_string.end()) {
            toStore += it->second;
        }
    }
    void AVOutputTV::getDisplayModeStringFromEnum(int value, std::string &toStore)
    {
        static const char* display_mode_string[] = {
            [tvDisplayMode_4x3]    = "TV 4X3 PILLARBOX",
            [tvDisplayMode_16x9]   = "TV 16X9 STRETCH",
            [tvDisplayMode_FULL]   = "TV FULL",
            [tvDisplayMode_NORMAL] = "TV NORMAL",
            [tvDisplayMode_AUTO]   = "TV AUTO",
            [tvDisplayMode_DIRECT] = "TV DIRECT",
            [tvDisplayMode_ZOOM]   = "TV ZOOM"
        };

        toStore.clear();
        if (value >= 0 && value < tvDisplayMode_MAX && display_mode_string[value]) {
            toStore += display_mode_string[value];
        } else {
            toStore += "TV AUTO";
        }
    }

    void AVOutputTV::getBacklightModeStringFromEnum(int value, std::string& toStore)
    {
        toStore.clear();
        switch (static_cast<tvBacklightMode_t>(value)) {
            case tvBacklightMode_MANUAL:
                toStore = "Manual";
                break;
            case tvBacklightMode_AMBIENT:
                toStore = "Ambient";
                break;
            case tvBacklightMode_ECO:
                toStore = "Eco";
                break;
            default:
                toStore = "Unknown";
                break;
        }
    }

    void AVOutputTV::getSdrGammaStringFromEnum(tvSdrGamma_t value, std::string& str)
    {
        switch (value)
        {
            case tvSdrGamma_1_8:
                str = "1.8";
                break;
            case tvSdrGamma_1_9:
                str = "1.9";
                break;
            case tvSdrGamma_2_0:
                str = "2.0";
                break;
            case tvSdrGamma_2_1:
                str = "2.1";
                break;
            case tvSdrGamma_2_2:
                str = "2.2";
                break;
            case tvSdrGamma_2_3:
                str = "2.3";
                break;
            case tvSdrGamma_2_4:
                str = "2.4";
                break;
            case tvSdrGamma_BT_1886:
                str = "BT.1886";
                break;
            case tvSdrGamma_INVALID:
            default:
                str = "Unknown";
                LOGERR("Invalid or unsupported SDR Gamma enum: %d", value);
                break;
        }
    }

    int AVOutputTV::getCurrentPictureMode(char *picMode)
    {
        tvError_t  ret = tvERROR_NONE;
        TR181_ParamData_t param;
        std::string tr181_param_name;
        tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;

        ret = GetCurrentVideoSource(&currentSource);
        if(ret != tvERROR_NONE) {
            LOGERR("GetCurrentVideoSource() Failed set source to default\n");
            return 0;
        }

        tvVideoFormatType_t current_format = VIDEO_FORMAT_NONE;
        GetCurrentVideoFormat(&current_format);
        if ( current_format  == VIDEO_FORMAT_NONE) {
	    current_format  = VIDEO_FORMAT_SDR;
	}

        tr181_param_name += (m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED) ?
                            std::string(AVOUTPUT_SOURCE_PICTUREMODE_STRING_RFC_PARAM) :
                            std::string(AVOUTPUT_V2_SOURCE_PICTUREMODE_STRING_RFC_PARAM);
        tr181_param_name += "." + convertSourceIndexToStringV2(currentSource) + "." + "Format."+convertVideoFormatToStringV2(current_format)+"."+"PictureModeString";

        memset(&param, 0, sizeof(param));

        tr181ErrorCode_t err = getLocalParam(rfc_caller_id, tr181_param_name.c_str(), &param);
        if ( err == tr181Success ) {
            strncpy(picMode, param.value, strlen(param.value)+1);
            //LOGINFO("getLocalParam success, mode = %s\n", picMode);
            return 1;
        }
        else {
            LOGWARN("getLocalParam failed for %s, falling back to HAL default picture mode\n", tr181_param_name.c_str());
            tvPQModeIndex_t defaultMode = PQ_MODE_INVALID;
            tvError_t halRet = GetDefaultPQMode(currentSource, current_format, &defaultMode);
            if (halRet == tvERROR_NONE) {
                std::string defaultModeStr;
                if (m_pictureModeStatus == tvERROR_OPERATION_NOT_SUPPORTED)
                    defaultModeStr = convertPictureIndexToString(defaultMode);
                else
                    defaultModeStr = convertPictureIndexToStringV2(defaultMode);
                if (!defaultModeStr.empty()) {
                    strncpy(picMode, defaultModeStr.c_str(), PIC_MODE_NAME_MAX - 1);
                    picMode[PIC_MODE_NAME_MAX - 1] = '\0';
                    LOGINFO("getCurrentPictureMode: HAL default mode = '%s'\n", picMode);
                    return 1;
                }
                LOGERR("getCurrentPictureMode: HAL returned default mode index %d, but conversion to string failed\n", defaultMode);
                return 0;
            }
            LOGERR("getCurrentPictureMode: HAL default fallback failed (ret=%d)\n", halRet);
            return 0;
        }
    }
    
    tvDolbyMode_t AVOutputTV::GetDolbyVisionEnumFromModeString(const char* modeString)
    {
        if (strcmp(modeString, "Invalid") == 0) {
            return tvDolbyMode_Invalid;
        } else if (strcmp(modeString, "Dark") == 0) {
            return tvDolbyMode_Dark;
        } else if (strcmp(modeString, "Bright") == 0) {
            return tvDolbyMode_Bright;
        } else if (strcmp(modeString, "Game") == 0) {
            return tvDolbyMode_Game;
        }
        return tvDolbyMode_Invalid; // Default case for invalid input
    }

    std::string AVOutputTV::getDolbyModeStringFromEnum( tvDolbyMode_t mode)
    {
            std::string value;
            switch(mode) {
                case tvDolbyMode_Dark:
                case tvHDR10Mode_Dark:
                case tvHLGMode_Dark:
                     value = "Dark";
                     break;
                case tvDolbyMode_Bright:
                case tvHDR10Mode_Bright:
                case tvHLGMode_Bright:
                     value = "Bright";
                     break;
	        case tvDolbyMode_Game:
                case tvHDR10Mode_Game:
                case tvHLGMode_Game:
                    value = "Game";
                    break;
                default:
                    break;
            }

            return value;
    }

    int AVOutputTV::getAvailableCapabilityModesWrapper(std::string param, std::string & outparam)
    {
        tvError_t err = tvERROR_NONE;
        capVectors_t info;

         err = getParamsCaps(param,info);
         if (err != tvERROR_NONE) {
             LOGERR("%s: failed to get [%s] capability \n", __FUNCTION__, param.c_str());
             return -1;
         }
         outparam = convertToString(info.rangeVector);

         return 0;
    }

    int AVOutputTV::getAvailableCapabilityModes( capDetails_t &info)
    {
        if ((info.pqmode.compare("none") == 0 )) {
            if (getAvailableCapabilityModesWrapper("PictureMode", info.pqmode) != 0) {
                LOGERR("%s: failed to get picture mode capability \n", __FUNCTION__);
                return -1;
            }
        }

        if( (info.source.compare("none") == 0)) {
            if (getAvailableCapabilityModesWrapper("VideoSource",info.source) != 0) {
                LOGERR("%s: failed to get source capability \n", __FUNCTION__);
                return -1;
            }
        }

        if( (info.format.compare("none") == 0) ) {
            if (getAvailableCapabilityModesWrapper("VideoFormat",info.format) != 0) {
                LOGERR("%s: failed to get format capability \n", __FUNCTION__);
                return -1;
            }
        }
        return 0;
    }

    int AVOutputTV::getCapabilitySource(JsonArray & rangeArray)
    {
        capVectors_t info;

        tvError_t ret = getParamsCaps("VideoSource",info);

        if(ret != tvERROR_NONE) {
            return -1;
        }
        else {
            if ((info.rangeVector.front()).compare("none") != 0) {
                for (unsigned int index = 0; index < info.rangeVector.size(); index++) {
                    rangeArray.Add(info.rangeVector[index]);
                }
            }
        }
        return 0;
    }

    int AVOutputTV::getRangeCapability(std::string param, std::vector<std::string> & rangeInfo)
    {
        capVectors_t info;

        tvError_t ret = getParamsCaps(param,info);

        if(ret != tvERROR_NONE) {
            return -1;
        }
        else {
            if ((info.rangeVector.front()).compare("none") != 0) {
                rangeInfo = info.rangeVector;
            }
        }
        return 0;
    }

    void AVOutputTV::getDynamicAutoLatencyConfig()
    {
        RFC_ParamData_t param = {0};
        WDMP_STATUS status = getRFCParameter((char *)AVOUTPUT_RFC_CALLERID, AVOUTPUT_DALS_RFC_PARAM, &param);
        LOGINFO("RFC value for DALS - %s", param.value);
        if(WDMP_SUCCESS == status && param.type == WDMP_BOOLEAN && (strncasecmp(param.value,"true",4) == 0)) {
            m_isDalsEnabled = true;
            LOGINFO("Value of m_isDalsEnabled is %d", m_isDalsEnabled);
        }
        else {
            LOGINFO("Failed to fetch RFC or DALS is disabled");
        }
    }


    tvError_t AVOutputTV::getUserSelectedAspectRatio (tvDisplayMode_t* mode)
    {
        tvError_t ret = tvERROR_GENERAL;
#if !defined (HDMIIN_4K_ZOOM)
        LOGINFO("%s:mode selected is: %d", __FUNCTION__, m_videoZoomMode);
        if (AVOutputTV::instance->m_isDisabledHdmiIn4KZoom) {
            if (!(AVOutputTV::instance->m_currentHdmiInResoluton < static_cast<int>(Exchange::IDeviceSettingsVideoPort::DS_VIDEO_PIXELRES_3840X2160) ||
               (static_cast<int>(Exchange::IDeviceSettingsVideoPort::DS_VIDEO_PIXELRES_MAX) == AVOutputTV::instance->m_currentHdmiInResoluton))) {
                *mode = (tvDisplayMode_t)AVOutputTV::instance->m_videoZoomMode;
                LOGWARN("%s: Getting zoom mode %d for display, for 4K and above", __FUNCTION__, *mode);
                return tvERROR_NONE;
            }
        }
#endif
        ret = GetAspectRatio(mode);
        return ret;
    }

    void AVOutputTV::broadcastLowLatencyModeChangeEvent(bool lowLatencyMode)
    {
           LOGINFO("Entry:%d\n",lowLatencyMode);
           JsonObject response;
           response["lowLatencyMode"] = lowLatencyMode;
           sendNotify("gameModeEvent", response);
    }

    tvError_t AVOutputTV::setAspectRatioZoomSettings(tvDisplayMode_t mode)
    {
        tvError_t ret = tvERROR_GENERAL;
        LOGINFO("%s: mode selected is: %d", __FUNCTION__, m_videoZoomMode);

        // backup the selected zoom mode
        m_videoZoomMode = mode;
#if !defined (HDMIIN_4K_ZOOM)
        if (AVOutputTV::instance->m_isDisabledHdmiIn4KZoom) {
            if (AVOutputTV::instance->m_currentHdmiInResoluton < static_cast<int>(Exchange::IDeviceSettingsVideoPort::DS_VIDEO_PIXELRES_3840X2160) ||
                (static_cast<int>(Exchange::IDeviceSettingsVideoPort::DS_VIDEO_PIXELRES_MAX) == AVOutputTV::instance->m_currentHdmiInResoluton)) {
                LOGWARN("%s: Setting %d zoom mode for below 4K", __FUNCTION__, m_videoZoomMode);
#endif
                ret = SetAspectRatio(mode);
#if !defined (HDMIIN_4K_ZOOM)
            }
            else {
                LOGWARN("%s: Setting auto zoom mode for 4K and above", __FUNCTION__);
                ret = SetAspectRatio(tvDisplayMode_AUTO);
            }
        }
        else {
            LOGWARN("%s: HdmiInput is not started yet. m_isDisabledHdmiIn4KZoom: %d", __FUNCTION__, AVOutputTV::instance->m_isDisabledHdmiIn4KZoom);
            ret = SetAspectRatio((tvDisplayMode_t)m_videoZoomMode);
        }
#endif
        return ret;
    }

    tvError_t AVOutputTV::setDefaultAspectRatio()
    {
        tvDisplayMode_t mode = tvDisplayMode_MAX;
        tvError_t ret = tvERROR_NONE;

        tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;
        tvVideoFormatType_t currentFormat = VIDEO_FORMAT_SDR;
        tvPQModeIndex_t pqmodeIndex = PQ_MODE_INVALID;
        int value = 0;

        if (GetCurrentVideoSource(&currentSource) != tvERROR_NONE) {
            LOGERR("GetCurrentVideoSource() failed\n");
            return tvERROR_GENERAL;
        }

        if (GetCurrentVideoFormat(&currentFormat) != tvERROR_NONE) {
            LOGERR("GetCurrentVideoFormat() failed\n");
            return tvERROR_GENERAL;
        }

        if (currentFormat == VIDEO_FORMAT_NONE) {
            currentFormat = VIDEO_FORMAT_SDR;
        }

        //  Directly fetch default PQ mode
        if (GetDefaultPQMode(currentSource, currentFormat, &pqmodeIndex) != tvERROR_NONE ||
            pqmodeIndex == PQ_MODE_INVALID) {
            LOGERR("GetDefaultPQMode() failed\n");
            return tvERROR_GENERAL;
        }

        //  Fetch default Aspect Ratio
        if (GetDefaultPQParams(pqmodeIndex, currentSource, currentFormat,
                            PQ_PARAM_ASPECT_RATIO, &value) != tvERROR_NONE) {
            LOGERR("GetDefaultPQParams failed for pqmode=%d source=%d format=%d\n",
                pqmodeIndex, currentSource, currentFormat);
            return tvERROR_GENERAL;
        }
	    if (value < 0 || value >= tvDisplayMode_MAX) {
             LOGWARN("Unexpected AspectRatio default: %d, falling back to TV AUTO\n", value);
             value = tvDisplayMode_AUTO;
        }
        mode = static_cast<tvDisplayMode_t>(value);
        ret = setAspectRatioZoomSettings(mode);

        if (ret != tvERROR_NONE) {
            LOGERR("AspectRatio set failed: %s\n", getErrorString(ret).c_str());
        } else {
            std::string aspectRatioString;
            getDisplayModeStringFromEnum(static_cast<int>(mode), aspectRatioString);
            LOGINFO("ZoomMode initialized from pq.db default, value: %d (%s)\n",
                    static_cast<int>(mode), aspectRatioString.c_str());
        }

        return ret;
    }

    tvError_t AVOutputTV::setDefaultAutoBacklightMode()
    {
        tvBacklightMode_t blMode = tvBacklightMode_MANUAL;
        tvError_t ret = tvERROR_NONE;

        tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;
        tvVideoFormatType_t currentFormat = VIDEO_FORMAT_SDR;
        tvPQModeIndex_t pqmodeIndex = PQ_MODE_INVALID;
        int value = 0;

        if (GetCurrentVideoSource(&currentSource) != tvERROR_NONE) {
            LOGERR("GetCurrentVideoSource() failed\n");
            return tvERROR_GENERAL;
        }

        if (GetCurrentVideoFormat(&currentFormat) != tvERROR_NONE) {
            LOGERR("GetCurrentVideoFormat() failed\n");
            return tvERROR_GENERAL;
        }

        if (currentFormat == VIDEO_FORMAT_NONE) {
            currentFormat = VIDEO_FORMAT_SDR;
        }

        // Directly fetch default PQ mode
        if (GetDefaultPQMode(currentSource, currentFormat, &pqmodeIndex) != tvERROR_NONE ||
            pqmodeIndex == PQ_MODE_INVALID) {
            LOGERR("GetDefaultPQMode() failed\n");
            return tvERROR_GENERAL;
        }

        // Fetch default BacklightMode
        if (GetDefaultPQParams(pqmodeIndex, currentSource, currentFormat,
                            PQ_PARAM_BACKLIGHT_MODE, &value) != tvERROR_NONE) {
            LOGERR("GetDefaultPQParams failed for pqmode=%d source=%d format=%d\n",
                pqmodeIndex, currentSource, currentFormat);
            return tvERROR_GENERAL;
        }

        switch (value) {
            case tvBacklightMode_NONE:
                blMode = tvBacklightMode_NONE;
                break;
            case tvBacklightMode_MANUAL:
                blMode = tvBacklightMode_MANUAL;
                break;
            case tvBacklightMode_AMBIENT:
                blMode = tvBacklightMode_AMBIENT;
                break;
            case tvBacklightMode_ECO:
                blMode = tvBacklightMode_ECO;
                break;
            default:
                LOGWARN("Unexpected BacklightMode: %d, fallback to MANUAL\n", value);
                blMode = tvBacklightMode_MANUAL;
                break;
        }

        ret = SetCurrentBacklightMode(blMode);

        if (ret != tvERROR_NONE) {
            LOGERR("AutoBacklightMode set failed: %s\n", getErrorString(ret).c_str());
        } else {
            std::string backlightModeString;
            getBacklightModeStringFromEnum(static_cast<int>(blMode), backlightModeString);
            LOGINFO("AutoBacklightMode initialized from pq.db default, value: %d (%s)\n",
                    static_cast<int>(blMode), backlightModeString.c_str());
        }

        return ret;
    }
    int AVOutputTV::getCMSComponentEnumFromString(const std::string& component, tvComponentType_t& value)
    {
        int ret = 0;
	
        if( component.compare("Luma") == 0 )
            value = COMP_LUMA;
        else if( component.compare("Saturation") == 0 )
            value =  COMP_SATURATION;
        else if( component.compare("Hue") == 0 )
           value = COMP_HUE;
        else
           ret = -1;
		
        return ret;
    }

    int AVOutputTV::getCMSColorEnumFromString(const std::string& color,tvDataComponentColor_t& value)
    {
        int ret = 0;
	
        if( color.compare("Red") == 0 )
            value = tvDataColor_RED;
        else if( color.compare("Green") == 0 )
            value = tvDataColor_GREEN;
        else if( color.compare("Blue") == 0 )
            value = tvDataColor_BLUE;
        else if( color.compare("Yellow") == 0)
            value = tvDataColor_YELLOW;
        else if( color.compare("Cyan") == 0)
            value = tvDataColor_CYAN;
        else if( color.compare("Magenta") == 0)
            value = tvDataColor_MAGENTA;
        else
            ret = -1;
	
        return ret;
    }

    int AVOutputTV::getColorTempEnumFromString(std::string color, tvColorTemp_t& value)
    {
        int ret = 0;
	
        if( color.compare("Standard") == 0 )
            value = tvColorTemp_STANDARD;
        else if( color.compare("Warm") == 0 )
            value =  tvColorTemp_WARM;
        else if( color.compare("Cold") == 0 )
            value = tvColorTemp_COLD;
        else if( color.compare("UserDefined") == 0 )
            value =tvColorTemp_USER;
        else if( color.compare("Supercold") == 0 )
            value = tvColorTemp_SUPERCOLD;
        else if( color.compare("BoostStandard") == 0 )
            value = tvColorTemp_BOOST_STANDARD;
        else if( color.compare("BoostWarm") == 0 )
            value = tvColorTemp_BOOST_WARM;
        else if( color.compare("BoostCold") == 0 )
            value = tvColorTemp_BOOST_COLD;
        else if( color.compare("BoostUserDefined") == 0 || color.compare("BoostUser") == 0 )
            value = tvColorTemp_BOOST_USER;
        else if( color.compare("BoostSupercold") == 0 )
            value = tvColorTemp_BOOST_SUPERCOLD;
        else
            ret = -1;
        return ret;
    }

    void AVOutputTV::syncCMSParams( )
    {
        int level = 0;
        std::string cmsParam;
        tvPQParameterIndex_t tvPQEnum;
        capDetails_t inputInfo;
        tvDataComponentColor_t colors[] = {tvDataColor_RED,tvDataColor_GREEN,tvDataColor_BLUE,tvDataColor_YELLOW,tvDataColor_CYAN,tvDataColor_MAGENTA};
        
        inputInfo.pqmode = "none";
        inputInfo.source = "none";
        inputInfo.format = "none";

        for ( int component = COMP_HUE; component < COMP_MAX;component++) {
            for(int count = 0;count < (int)(sizeof(colors)/sizeof(colors[0])); ++count) {
                tvDataComponentColor_t color = colors[count];
                std::string componentString = getCMSComponentStringFromEnum((tvComponentType_t)component);
                std::string colorString = getCMSColorStringFromEnum((tvDataComponentColor_t)color);
                cmsParam = componentString+"."+colorString;
			
                if ( convertCMSParamToPQEnum(componentString,colorString,tvPQEnum) != 0 ) {
                    LOGINFO("%s: %s/%s Param Not Found \n",__FUNCTION__,componentString.c_str(),componentString.c_str());
                    continue;
                }

                inputInfo.color = colorString;
                inputInfo.component = componentString;
                if( !updateAVoutputTVParam("sync","CMS", inputInfo,tvPQEnum,level))
                    LOGINFO("CMS Successfully Synced to Drive Cache\n");
                else
                    LOGERR("CMS Sync to cache Failed !!!\n");
            }
        }
    }

    void AVOutputTV::syncWBParams( )
    {
        int level = 0;
        tvPQParameterIndex_t tvPQEnum;
        capDetails_t inputInfo;
	
        inputInfo.pqmode = "none";
        inputInfo.source = "none";
        inputInfo.format = "none";
	
        for( int colorIndex= tvWB_COLOR_RED; colorIndex < tvWB_COLOR_MAX; colorIndex++) {
           for(int controlIndex = tvWB_CONTROL_GAIN;controlIndex < tvWB_CONTROL_MAX;controlIndex++) {
                inputInfo.control = getWBControlStringFromEnum((tvWBControl_t)controlIndex);
                inputInfo.color   = getWBColorStringFromEnum((tvWBColor_t)colorIndex);

                if ( convertWBParamToPQEnum(inputInfo.control,inputInfo.color,tvPQEnum) != 0 ) {
                    LOGERR("%s: %s/%s Param Not Found \n",__FUNCTION__,inputInfo.control.c_str(),inputInfo.color.c_str());
                    continue;
                }
	        // Coverity fix: Check return value to prevent undefined behavior
                // The function returns 0 on success non-zero on failure, must be validated
                if (updateAVoutputTVParam("sync","WhiteBalance",inputInfo,tvPQEnum,level) != 0) {
                    LOGERR("%s: updateAVoutputTVParam failed for WhiteBalance sync\n", __FUNCTION__);
                }	
            }
        }
    }
    

    int AVOutputTV:: convertCMSParamToPQEnum(const std::string component, const std::string color,tvPQParameterIndex_t& value) {
    // Create a map to associate color-component pairs with enum values
        int ret = 0;
        static const std::unordered_map<std::string, tvPQParameterIndex_t> colorComponentMap = {
            {"SaturationRed", PQ_PARAM_CMS_SATURATION_RED},
            {"SaturationGreen", PQ_PARAM_CMS_SATURATION_GREEN},
            {"SaturationBlue", PQ_PARAM_CMS_SATURATION_BLUE},
            {"SaturationCyan", PQ_PARAM_CMS_SATURATION_CYAN},
            {"SaturationMagenta", PQ_PARAM_CMS_SATURATION_MAGENTA},
            {"SaturationYellow", PQ_PARAM_CMS_SATURATION_YELLOW},
            {"HueRed", PQ_PARAM_CMS_HUE_RED},
            {"HueGreen", PQ_PARAM_CMS_HUE_GREEN},
            {"HueBlue", PQ_PARAM_CMS_HUE_BLUE},
            {"HueCyan", PQ_PARAM_CMS_HUE_CYAN},
            {"HueMagenta", PQ_PARAM_CMS_HUE_MAGENTA},
            {"HueYellow", PQ_PARAM_CMS_HUE_YELLOW},
            {"LumaRed", PQ_PARAM_CMS_LUMA_RED},
            {"LumaGreen", PQ_PARAM_CMS_LUMA_GREEN},
            {"LumaBlue", PQ_PARAM_CMS_LUMA_BLUE},
            {"LumaCyan", PQ_PARAM_CMS_LUMA_CYAN},
            {"LumaMagenta", PQ_PARAM_CMS_LUMA_MAGENTA},
            {"LumaYellow", PQ_PARAM_CMS_LUMA_YELLOW}
        };

        // Create the key by concatenating the component and color
        std::string key = component + color;

        // Look up the key in the map
        auto it = colorComponentMap.find(key);
        if (it != colorComponentMap.end()) {
            value = it->second;
            ret = 0;
        } else {
            LOGERR("%s : Invalid color/component\n",__FUNCTION__);
            ret = -1;
        }
        return ret;
    }

    int AVOutputTV:: convertWBParamToRGBEnum(const std::string color,std::string control,tvRGBType_t &value)
    {
        // Create a map to associate color-ntrol pairs with enum values
        int ret = 0;
        static const std::unordered_map<std::string, tvRGBType_t> colorControlMap = {
            {"RedGain", R_GAIN},
            {"GreenGain", G_GAIN},
            {"BlueGain", B_GAIN},
            {"RedOffset", R_POST_OFFSET},
            {"GreenOffset", G_POST_OFFSET},
            {"BlueOffset", B_POST_OFFSET}
        };

        // Create the key by concatenating the color and control
        std::string key = color + control;

        // Look up the key in the map
        auto it = colorControlMap.find(key);
        if (it != colorControlMap.end()) {
            value = it->second;
            ret = 0;
        } else {
            LOGERR("%s : Invalid color/control\n",__FUNCTION__);
            ret = -1;
        }
        return ret; 
    }

    int AVOutputTV:: convertWBParamToPQEnum(const std::string control, const std::string color,tvPQParameterIndex_t& value) {
    // Create a map to associate color-component pairs with enum values
	    int ret = 0;
        static const std::unordered_map<std::string, tvPQParameterIndex_t> colorControlMap = {
            {"RedGain", PQ_PARAM_WB_GAIN_RED},
            {"RedOffset", PQ_PARAM_WB_OFFSET_RED},
            {"GreenGain", PQ_PARAM_WB_GAIN_GREEN},
            {"GreenOffset", PQ_PARAM_WB_OFFSET_GREEN},
            {"BlueGain", PQ_PARAM_WB_GAIN_BLUE},
            {"BlueOffset", PQ_PARAM_WB_OFFSET_BLUE},
        };

        // Create the key by concatenating the component and color
        std::string key = color+control;

        // Look up the key in the map
        auto it = colorControlMap.find(key);
        if (it != colorControlMap.end()) {
            value = it->second;
            ret = 0;
        } else {
            LOGERR("%s : Invalid color/control\n",__FUNCTION__);
            ret = -1;
        }
        return ret;
    }

    std::string AVOutputTV::getCMSColorStringFromEnum(tvDataComponentColor_t value)
    {
        switch(value)
        {
            case tvDataColor_RED: return "Red";
            case tvDataColor_GREEN: return "Green";
            case tvDataColor_BLUE: return "Blue";
            case tvDataColor_YELLOW: return "Yellow";
            case tvDataColor_CYAN: return "Cyan";
            case tvDataColor_MAGENTA: return "Magenta";
            default : return "Max";
        }
    }

    std::string AVOutputTV::getCMSComponentStringFromEnum(tvComponentType_t value) {
        switch(value) {
            case COMP_HUE: return "Hue";
            case COMP_SATURATION: return "Saturation";
            case COMP_LUMA: return "Luma";
            default : return "Max";
        }
    }

    std::string AVOutputTV::getWBColorStringFromEnum(tvWBColor_t value) {
        switch(value) {
            case tvWB_COLOR_RED: return "Red";
            case tvWB_COLOR_GREEN: return "Green";
            case tvWB_COLOR_BLUE: return "Blue";
            default : return "Max";
        }
    }

    std::string AVOutputTV::getWBControlStringFromEnum(tvWBControl_t value) {
        switch(value)
        {
            case tvWB_CONTROL_GAIN: return "Gain";
            case tvWB_CONTROL_OFFSET: return "Offset";
            default: return "Max";
        }
    }

    int AVOutputTV::getWBColorEnumFromString(const std::string& color,tvWBColor_t& value) {
        int ret = 0;
	
        if( color.compare("Red") == 0 )
            value = tvWB_COLOR_RED;
        else if( color.compare("Green") == 0 )
            value = tvWB_COLOR_GREEN;
        else if( color.compare("Blue") == 0 )
            value = tvWB_COLOR_BLUE;
        else
            ret = -1;
	
        return ret;
    }

    int AVOutputTV::getWBControlEnumFromString(const std::string& color,tvWBControl_t& value) {
        int ret = 0;
	
        if( color.compare("Gain") == 0 )
            value = tvWB_CONTROL_GAIN;
        else if( color.compare("Offset") == 0 )
            value = tvWB_CONTROL_OFFSET;
        else
            ret = -1;
	
        return ret;
    }

    std::string  AVOutputTV::getColorTemperatureStringFromEnum(tvColorTemp_t value) {
        switch(value)  {
            case tvColorTemp_STANDARD: return "Standard";
            case tvColorTemp_WARM: return "Warm";
            case tvColorTemp_COLD: return "Cold";
            case tvColorTemp_USER: return "UserDefined";
            case tvColorTemp_SUPERCOLD: return "Supercold";
            case tvColorTemp_BOOST_STANDARD: return "BoostStandard";
            case tvColorTemp_BOOST_WARM: return "BoostWarm";
            case tvColorTemp_BOOST_COLD: return "BoostCold";
            case tvColorTemp_BOOST_USER: return "BoostUserDefined";
            case tvColorTemp_BOOST_SUPERCOLD: return "BoostSupercold";
            default : return "Standard";
        }
    }

    int AVOutputTV:: validateCMSParameter(std::string component,int inputValue)
    {
        capVectors_t info;
        tvError_t ret = getParamsCaps("CMS", info);

        LOGINFO("%s : component : %s inputValue : %d\n",__FUNCTION__,component.c_str(),inputValue);

        if (ret != tvERROR_NONE) {
            LOGERR("Failed to fetch the range capability \n");
            return -1;
        }
	
        if( component == "Saturation" ) {
            if (inputValue < stoi(info.rangeVector[0]) || inputValue > std::stoi(info.rangeVector[1])) {
                LOGERR("wrong Input value[%d] for %s\n", inputValue,component.c_str());
                return -1;
            }
        } else if ( component == "Hue" ) {
            if (inputValue < stoi(info.rangeVector[2]) || inputValue > std::stoi(info.rangeVector[3])) {
                LOGERR("wrong Input value[%d] for %s\n", inputValue,component.c_str());
                return -1;
            }
    	} else if ( component == "Luma" ) {
            if (inputValue < stoi(info.rangeVector[4]) || inputValue > std::stoi(info.rangeVector[5])) {
                LOGERR("wrong Input value[%d] for %s\n", inputValue,component.c_str());
                return -1;
            }
        }
        return 0;
    }

    int AVOutputTV:: validateWBParameter(std::string param,std::string control,int inputValue)
    {
        capVectors_t info;
        tvError_t ret = getParamsCaps(param, info);

        if (ret != tvERROR_NONE) {
            LOGERR("Failed to fetch the range capability[%s] \n", param.c_str());
            return -1;
        }
	
        if( control == "Gain" ) {
            if (inputValue < stoi(info.rangeVector[0]) || inputValue > std::stoi(info.rangeVector[1])) {
                LOGERR("wrong Input value[%d] for %s\n", inputValue,control.c_str());
                return -1;
            }
        } else if ( control == "Offset" ) {
            if (inputValue < stoi(info.rangeVector[2]) || inputValue > std::stoi(info.rangeVector[3])) {
                LOGERR("wrong Input value[%d] for %s\n", inputValue,control.c_str());
                return -1;
	    }
        }
        return 0;
    }
//JSON Based V2 Helpers
    const std::unordered_map<int, std::string> AVOutputTV::pqModeMap = {
        {PQ_MODE_SPORTS, "Sports"},
        {PQ_MODE_THEATER, "Theater"},
        {PQ_MODE_GAME, "Game"},
        {PQ_MODE_IQ, "IQ"},
        {PQ_MODE_DARK, "Dark"},
        {PQ_MODE_BRIGHT, "Bright"},
        {PQ_MODE_AIPQ, "AI PQ"},
        {PQ_MODE_STANDARD, "Standard"},
        {PQ_MODE_VIVID, "Vivid"},
        {PQ_MODE_ENERGY_SAVING, "EnergySaving"},
        {PQ_MODE_DISABLE, "PQ Disable"},
        {PQ_MODE_CUSTOM, "Custom"},
        {PQ_MODE_GRAPHICS, "Graphics"},
        {PQ_MODE_VIVID2, "Vivid2"},
        {PQ_MODE_FMM, "FilmMaker"}
    };

    const std::unordered_map<int, std::string> AVOutputTV::videoFormatMap = {
        {VIDEO_FORMAT_NONE, "None"},
        {VIDEO_FORMAT_SDR, "SDR"},
        {VIDEO_FORMAT_HDR10, "HDR10"},
        {VIDEO_FORMAT_HDR10PLUS, "HDR10Plus"},
        {VIDEO_FORMAT_DV, "DV"},
        {VIDEO_FORMAT_HLG, "HLG"},
        {VIDEO_FORMAT_PRIMESL, "PRIMESL"},
        {VIDEO_FORMAT_MVC, "MVC"}
    };
    const std::unordered_map<int, std::string> AVOutputTV::videoSrcMap = {
        {VIDEO_SOURCE_ANALOGUE,   "Analogue"},
        {VIDEO_SOURCE_COMPOSITE1, "Composite1"},
        {VIDEO_SOURCE_COMPOSITE2, "Composite2"},
        {VIDEO_SOURCE_YPBPR1,     "Component1"},
        {VIDEO_SOURCE_YPBPR2,     "Component2"},
        {VIDEO_SOURCE_HDMI1,      "HDMI1"},
        {VIDEO_SOURCE_HDMI2,      "HDMI2"},
        {VIDEO_SOURCE_HDMI3,      "HDMI3"},
        {VIDEO_SOURCE_HDMI4,      "HDMI4"},
        {VIDEO_SOURCE_VGA,        "VGA"},
        {VIDEO_SOURCE_IP,         "IP"},
        {VIDEO_SOURCE_TUNER,      "Tuner"},
        {VIDEO_SOURCE_SVIDEO,     "SVideo"}
    };
    const std::unordered_map<int, std::string> AVOutputTV::backlightModeMap = {
        {tvBacklightMode_MANUAL, "Manual"},
        {tvBacklightMode_AMBIENT,  "Ambient"},
        {tvBacklightMode_ECO, "Eco"}
    };

    std::unordered_map<std::string, tvPQModeIndex_t> AVOutputTV::pqModeReverseMap;
    std::unordered_map<std::string, tvVideoFormatType_t> AVOutputTV::videoFormatReverseMap;
    std::unordered_map<std::string, tvVideoSrcType_t> AVOutputTV::videoSrcReverseMap;
    bool AVOutputTV::reverseMapsInitialized = false;

    void AVOutputTV::initializeReverseMaps() {
        if (reverseMapsInitialized) return;

        for (const auto& entry : pqModeMap) {
            pqModeReverseMap[entry.second] = static_cast<tvPQModeIndex_t>(entry.first);
        }
        for (const auto& entry : videoFormatMap) {
            videoFormatReverseMap[entry.second] = static_cast<tvVideoFormatType_t>(entry.first);
        }
        for (const auto& entry : videoSrcMap) {
            videoSrcReverseMap[entry.second] = static_cast<tvVideoSrcType_t>(entry.first);
        }
        reverseMapsInitialized = true;
    }

    const std::unordered_map<std::string, int> AVOutputTV::backlightModeReverseMap = []{
        std::unordered_map<std::string, int> m;
        for (const auto& pair : AVOutputTV::backlightModeMap) m[pair.second] = pair.first;
        return m;
    }();

    std::string AVOutputTV::convertSourceIndexToStringV2(int source) {
        auto it = videoSrcMap.find(source);
        return (it != videoSrcMap.end()) ? it->second : "";
    }

    std::string AVOutputTV::convertVideoFormatToStringV2(int format) {
        auto it = videoFormatMap.find(format);
        return (it != videoFormatMap.end()) ? it->second : "";
    }

    std::string AVOutputTV::convertPictureIndexToStringV2(int pqmode) {
        auto it = pqModeMap.find(pqmode);
        return (it != pqModeMap.end()) ? it->second : "";
    }

    tvPQModeIndex_t AVOutputTV::convertPictureStringToIndexV2(const std::string& modeStr) {
        initializeReverseMaps();
        auto it = pqModeReverseMap.find(modeStr);
        if (it != pqModeReverseMap.end()) {
            return it->second;
        }
        LOGERR("Unknown Picture Mode string: %s", modeStr.c_str());
        return PQ_MODE_MAX;
    }

    tvVideoSrcType_t AVOutputTV::convertSourceStringToIndexV2(const std::string& srcStr) {
        initializeReverseMaps();
        auto it = videoSrcReverseMap.find(srcStr);
        if (it != videoSrcReverseMap.end()) {
            return it->second;
        }
        LOGERR("Unknown Video Source string: %s", srcStr.c_str());
        return VIDEO_SOURCE_MAX;
    }

    tvVideoFormatType_t AVOutputTV::convertVideoFormatStringToIndexV2(const std::string& fmtStr) {
        initializeReverseMaps();
        auto it = videoFormatReverseMap.find(fmtStr);
        if (it != videoFormatReverseMap.end()) {
            return it->second;
        }
        LOGERR("Unknown Video Format string: %s", fmtStr.c_str());
        return VIDEO_FORMAT_NONE;
    }

    uint32_t AVOutputTV::generateStorageIdentifierV2(std::string &key, std::string forParam, paramIndex_t info)
    {
        key += AVOUTPUT_GENERIC_STRING_RFC_PARAM;
        key += STRING_SOURCE + convertSourceIndexToStringV2(info.sourceIndex) + "." +
            STRING_PICMODE + convertPictureIndexToStringV2(info.pqmodeIndex) + "." +
            STRING_FORMAT + convertVideoFormatToStringV2(info.formatIndex) + ".";
        if( forParam == "CMS")
            key += STRING_COLOR+getCMSColorStringFromEnum((tvDataComponentColor_t)info.colorIndex)+std::string(".")+STRING_COMPONENT+getCMSComponentStringFromEnum((tvComponentType_t)info.componentIndex)+std::string(".");

        key += forParam;

        return tvERROR_NONE;
    }

    bool AVOutputTV::isValidSource(const std::vector<std::string>& sourceArray, tvVideoSrcType_t sourceIndex)
    {
        // If "Current" is passed, match the current source
        if (std::find(sourceArray.begin(), sourceArray.end(), "Current") != sourceArray.end()) {
            tvVideoSrcType_t currentSource = VIDEO_SOURCE_IP;
            GetCurrentVideoSource(&currentSource);
            return (sourceIndex == currentSource);
        }

        // Match against specific source strings
        const std::string srcStr = convertSourceIndexToStringV2(sourceIndex);
        return std::find(sourceArray.begin(), sourceArray.end(), srcStr) != sourceArray.end();
    }

    bool AVOutputTV::isValidFormat(const std::vector<std::string>& formatArray, tvVideoFormatType_t formatIndex)
    {
        // If "Current" is passed, match the current format
        if (std::find(formatArray.begin(), formatArray.end(), "Current") != formatArray.end()) {
            tvVideoFormatType_t currentFormat = VIDEO_FORMAT_NONE;
            GetCurrentVideoFormat(&currentFormat);
            return (formatIndex == currentFormat);
        }

        // Match against specific format strings
        const std::string fmtStr = convertVideoFormatToStringV2(formatIndex);
        return std::find(formatArray.begin(), formatArray.end(), fmtStr) != formatArray.end();
    }

    tvConfigContext_t AVOutputTV::getValidContextFromGetParameters(const JsonObject& parameters, const std::string& paramName)
    {
        tvConfigContext_t validContext = {PQ_MODE_INVALID, VIDEO_FORMAT_NONE, VIDEO_SOURCE_ALL};
        // Picture Mode
        std::string pictureModeStr;
        //"Current", empty string, or missing key as a cue to fetch system values
        if (!parameters.HasLabel("pictureMode") ||
            (pictureModeStr = parameters["pictureMode"].String()).empty() ||
            pictureModeStr == "Current")
        {
            char picMode[PIC_MODE_NAME_MAX] = {0};
            getCurrentPictureMode(picMode);
            std::string pictureModeStr(picMode);
            LOGINFO("Current Picture Mode: %s", picMode);
            validContext.pq_mode = static_cast<tvPQModeIndex_t>(
                pqModeReverseMap.count(pictureModeStr) ? pqModeReverseMap.at(pictureModeStr) : PQ_MODE_INVALID
            );
        }
        else
        {
            validContext.pq_mode = static_cast<tvPQModeIndex_t>(
                pqModeReverseMap.count(pictureModeStr) ? pqModeReverseMap.at(pictureModeStr) : PQ_MODE_INVALID
            );
        }
        // Video Format
        std::string videoFormatStr;
        if (!parameters.HasLabel("videoFormat") ||
            (videoFormatStr = parameters["videoFormat"].String()).empty() ||
            videoFormatStr == "Current")
        {
            GetCurrentVideoFormat(&validContext.videoFormatType);
        }
        else
        {
            validContext.videoFormatType = static_cast<tvVideoFormatType_t>(
                videoFormatReverseMap.count(videoFormatStr) ? videoFormatReverseMap.at(videoFormatStr) : VIDEO_FORMAT_NONE
            );
        }
        // Video Source
        std::string videoSourceStr;
        if (!parameters.HasLabel("videoSource") ||
            (videoSourceStr = parameters["videoSource"].String()).empty() ||
            videoSourceStr == "Current")
        {
            GetCurrentVideoSource(&validContext.videoSrcType);
        }
        else
        {
            validContext.videoSrcType = static_cast<tvVideoSrcType_t>(
                videoSrcReverseMap.count(videoSourceStr) ? videoSrcReverseMap.at(videoSourceStr) : VIDEO_SOURCE_ALL
            );
        }
        tvContextCaps_t* caps = getCapsForParam(paramName);
        LOGINFO("Looking for context: PQMode=%d, Format=%d, Source=%d",
            validContext.pq_mode, validContext.videoFormatType, validContext.videoSrcType);
        // Match context if caps exist
        if (caps && caps->num_contexts > 0) {
            for (size_t i = 0; i < caps->num_contexts; ++i) {
                const tvConfigContext_t& available = caps->contexts[i];

                if (available.videoSrcType == validContext.videoSrcType &&
                    available.videoFormatType == validContext.videoFormatType &&
                    available.pq_mode == validContext.pq_mode) {
                    return available; // valid context found
                }
            }
        }
        LOGWARN("No valid context found for %s with provided parameters", paramName.c_str());
        validContext = {PQ_MODE_INVALID, VIDEO_FORMAT_NONE, VIDEO_SOURCE_ALL};
        return validContext;
    }

    bool AVOutputTV::isGlobalParam(const JsonArray& arr) {
        return (arr.Length() == 0) ||
            (arr.Length() == 1 && (
                arr[0].String() == "Global" || arr[0].String() == "none"));
    }

    std::vector<tvPQModeIndex_t> AVOutputTV::extractPQModes(const JsonObject& parameters) {
        initializeReverseMaps();

        std::vector<tvPQModeIndex_t> pqModes;
        if (!parameters.HasLabel("pictureMode")) {
            return pqModes;
        }

        JsonArray pqmodeArray = parameters["pictureMode"].Array();
        pqModes.reserve(pqmodeArray.Length()); // Pre-allocate

        for (uint32_t i = 0; i < pqmodeArray.Length(); ++i) {
            std::string modeStr = pqmodeArray[i].String();

            if (modeStr == "Current") {
                char picMode[PIC_MODE_NAME_MAX] = {0};
                if (getCurrentPictureMode(picMode)) {
                    auto it = pqModeReverseMap.find(std::string(picMode));
                    if (it != pqModeReverseMap.end()) {
                        pqModes.push_back(it->second);
                    }
                }
            } else {
                auto it = pqModeReverseMap.find(modeStr);
                if (it != pqModeReverseMap.end()) {
                    pqModes.push_back(it->second);
                }
            }
        }
        return pqModes;
    }

    std::vector<tvVideoSrcType_t> AVOutputTV::extractVideoSources(const JsonObject& parameters) {
        initializeReverseMaps();

        std::vector<tvVideoSrcType_t> sources;
        if (!parameters.HasLabel("videoSource")) {
            return sources;
        }

        JsonArray sourceArray = parameters["videoSource"].Array();
        sources.reserve(sourceArray.Length()); // Pre-allocate

        for (uint32_t i = 0; i < sourceArray.Length(); ++i) {
            std::string srcStr = sourceArray[i].String();

            if (srcStr == "Current") {
                tvVideoSrcType_t sourceIndex = VIDEO_SOURCE_IP;
                if (GetCurrentVideoSource(&sourceIndex) == tvERROR_NONE) {
                    sources.push_back(sourceIndex);
                }
            } else {
                auto it = videoSrcReverseMap.find(srcStr);
                if (it != videoSrcReverseMap.end()) {
                    sources.push_back(it->second);
                }
            }
        }
        return sources;
    }

    std::vector<tvVideoFormatType_t> AVOutputTV::extractVideoFormats(const JsonObject& parameters) {
        initializeReverseMaps();

        std::vector<tvVideoFormatType_t> formats;
        if (!parameters.HasLabel("videoFormat")) {
            return formats;
        }

        JsonArray formatArray = parameters["videoFormat"].Array();
        formats.reserve(formatArray.Length()); // Pre-allocate

        for (uint32_t i = 0; i < formatArray.Length(); ++i) {
            std::string fmtStr = formatArray[i].String();

            if (fmtStr == "Current") {
                tvVideoFormatType_t formatIndex = VIDEO_FORMAT_NONE;
                GetCurrentVideoFormat(&formatIndex);
                if (formatIndex == VIDEO_FORMAT_NONE) {
                    formatIndex = VIDEO_FORMAT_SDR;
                }
                formats.push_back(formatIndex);
            } else {
                auto it = videoFormatReverseMap.find(fmtStr);
                if (it != videoFormatReverseMap.end()) {
                    formats.push_back(it->second);
                }
            }
        }
        return formats;
    }

    JsonArray AVOutputTV::getJsonArrayIfArray(const JsonObject& obj, const std::string& key) {
        return (obj.HasLabel(key.c_str()) && obj[key.c_str()].Content() == JsonValue::type::ARRAY)
            ? obj[key.c_str()].Array()
            : JsonArray(); // returns empty array
    }

    tvContextCaps_t* AVOutputTV::getCapsForParam(const std::string& paramName)
    {
        tvContextCaps_t* caps = nullptr;
        if (paramName == "Backlight") caps = m_backlightCaps;
        else if (paramName == "Brightness") caps = m_brightnessCaps;
        else if (paramName == "Contrast") caps = m_contrastCaps;
        else if (paramName == "Sharpness") caps = m_sharpnessCaps;
        else if (paramName == "Saturation") caps = m_saturationCaps;
        else if (paramName == "Hue") caps = m_hueCaps;
        else if (paramName == "ColorTemp") caps = m_colortempCaps;
        else if (paramName == "DimmingMode") caps = m_dimmingModeCaps;
        else if (paramName == "PictureMode") caps = m_pictureModeCaps;
        else if (paramName == "ZoomMode") caps = m_aspectRatioCaps;
        else if (paramName == "LowLatencyState") caps = m_lowLatencyStateCaps;
        else if (paramName == "PrecisionDetail") caps = m_precisionDetailCaps;
        else if (paramName == "LocalContrastEnhancement") caps = m_localContrastEnhancementCaps;
        else if (paramName == "MPEGNoiseReduction") caps = m_MPEGNoiseReductionCaps;
        else if (paramName == "DigitalNoiseReduction") caps = m_digitalNoiseReductionCaps;
        else if (paramName == "AISuperResolution") caps = m_AISuperResolutionCaps;
        else if (paramName == "MEMC") caps = m_MEMCCaps;
        else if (paramName == "BacklightMode") caps = m_backlightModeCaps;
        else if (paramName == "CMS") caps = m_cmsCaps;
        else if (paramName == "WhiteBalance") caps = m_wbContextCaps;
        else if (paramName == "SDRGamma") caps = m_sdrGammaModeCaps;
        else if (paramName == "DimmingLevel") caps = m_dimmingLevelCaps;
        else {
            LOGERR("Unknown ParamName: %s", paramName.c_str());
            return nullptr;
        }
        // Fallback to global pictureModeCaps if cap is empty
        if (!caps || caps->num_contexts == 0)
        caps = m_pictureModeCaps;

        return caps;
    }

    bool AVOutputTV::isParamValueSupported(const std::string& paramName, int value)
    {
        bool supported = false;
        tvError_t status = tvERROR_NONE;
        int maxValue = -1;
        if (paramName == "ColorTemp") {
            status = m_colorTempStatus;
            supported = status == tvERROR_NONE && m_colortemp != nullptr &&
                std::find(m_colortemp, m_colortemp + m_numColortemp,
                    static_cast<tvColorTemp_t>(value)) != m_colortemp + m_numColortemp;
        } else if (paramName == "DimmingMode") {
            status = m_dimmingModeStatus;
            supported = status == tvERROR_NONE && m_dimmingModes != nullptr &&
                std::find(m_dimmingModes, m_dimmingModes + m_numdimmingModes,
                    static_cast<tvDimmingMode_t>(value)) != m_dimmingModes + m_numdimmingModes;
        } else if (paramName == "BacklightMode") {
            status = m_backlightModeStatus;
            supported = status == tvERROR_NONE && m_backlightModes != nullptr &&
                std::find(m_backlightModes, m_backlightModes + m_numBacklightModes,
                    static_cast<tvBacklightMode_t>(value)) != m_backlightModes + m_numBacklightModes;
        } else if (paramName == "ZoomMode") {
            status = m_aspectRatioStatus;
            supported = status == tvERROR_NONE && m_aspectRatio != nullptr &&
                std::find(m_aspectRatio, m_aspectRatio + m_numAspectRatio,
                    static_cast<tvDisplayMode_t>(value)) != m_aspectRatio + m_numAspectRatio;
        } else if (paramName == "SDRGamma") {
            status = m_sdrGammaModeStatus;
            supported = status == tvERROR_NONE && m_sdrGammaModes != nullptr &&
                std::find(m_sdrGammaModes, m_sdrGammaModes + m_numsdrGammaModes,
                    static_cast<tvSdrGamma_t>(value)) != m_sdrGammaModes + m_numsdrGammaModes;
        } else if (paramName == "Backlight") {
            status = m_backlightStatus;
            maxValue = m_maxBacklight;
        } else if (paramName == "Brightness") {
            status = m_brightnessStatus;
            maxValue = m_maxBrightness;
        } else if (paramName == "Contrast") {
            status = m_contrastStatus;
            maxValue = m_maxContrast;
        } else if (paramName == "Sharpness") {
            status = m_sharpnessStatus;
            maxValue = m_maxSharpness;
        } else if (paramName == "Saturation") {
            status = m_saturationStatus;
            maxValue = m_maxSaturation;
        } else if (paramName == "Hue") {
            status = m_hueStatus;
            maxValue = m_maxHue;
        } else if (paramName == "LowLatencyState") {
            status = m_lowLatencyStateStatus;
            maxValue = m_maxlowLatencyState;
        } else if (paramName == "PrecisionDetail") {
            status = m_precisionDetailStatus;
            maxValue = m_maxPrecisionDetail;
        } else if (paramName == "LocalContrastEnhancement") {
            status = m_localContrastEnhancementStatus;
            maxValue = m_maxLocalContrastEnhancement;
        } else if (paramName == "MPEGNoiseReduction") {
            status = m_MPEGNoiseReductionStatus;
            maxValue = m_maxMPEGNoiseReduction;
        } else if (paramName == "DigitalNoiseReduction") {
            status = m_digitalNoiseReductionStatus;
            maxValue = m_maxDigitalNoiseReduction;
        } else if (paramName == "AISuperResolution") {
            status = m_AISuperResolutionStatus;
            maxValue = m_maxAISuperResolution;
        } else if (paramName == "MEMC") {
            status = m_MEMCStatus;
            maxValue = m_maxMEMC;
        } else if (paramName == "DimmingLevel") {
            status = m_dimmingLevelStatus;
            maxValue = m_maxDimmingLevel;
        } else {
            return true;
        }

        if (maxValue >= 0) {
            supported = status == tvERROR_NONE && value >= 0 && value <= maxValue;
        } else {
            status = supported ? tvERROR_NONE : status;
        }

        if (!supported) {
            LOGERR("%s: Value %d is not supported for %s (capability status: %d)",
                __FUNCTION__, value, paramName.c_str(), status);
        }
        return supported;
    }

    std::string AVOutputTV::getCurrentPictureModeAsString() {
        char picMode[PIC_MODE_NAME_MAX] = {0};
        if (!getCurrentPictureMode(picMode)) {
            LOGERR("Failed to get current picture mode");
            return "";
        }
        return picMode;
    }

    std::string AVOutputTV::getCurrentVideoSourceAsString() {
        tvVideoSrcType_t sourceIndex = VIDEO_SOURCE_IP;
        if (GetCurrentVideoSource(&sourceIndex) != tvERROR_NONE) {
            LOGERR("GetCurrentVideoSource failed");
            return "";
        }
        return convertSourceIndexToStringV2(sourceIndex);
    }

    std::string AVOutputTV::getCurrentVideoFormatAsString() {
        tvVideoFormatType_t formatIndex = VIDEO_FORMAT_NONE;
        if (GetCurrentVideoFormat(&formatIndex) != tvERROR_NONE || formatIndex == VIDEO_FORMAT_NONE) {
            formatIndex = VIDEO_FORMAT_SDR;
        }
        return convertVideoFormatToStringV2(formatIndex);
    }

    bool AVOutputTV::isWBParamSupported(const std::string& color,
                                   const std::string& control,
                                   const std::string& colorTemp)
    {
        return (std::find(m_wbColorList.begin(), m_wbColorList.end(), color) != m_wbColorList.end() &&
                std::find(m_wbControlList.begin(), m_wbControlList.end(), control) != m_wbControlList.end() &&
                std::find(m_wbColorTempList.begin(), m_wbColorTempList.end(), colorTemp) != m_wbColorTempList.end());
    }

    bool AVOutputTV::isSetRequiredForParam(const JsonObject& parameters, const std::string& paramName)
    {
        // Get current state once
        const std::string curPicMode = getCurrentPictureModeAsString();
        const std::string curSource  = getCurrentVideoSourceAsString();
        const std::string curFormat  = getCurrentVideoFormatAsString();

        // Helper to resolve a parameter to a list of effective values
        auto resolveParam = [&](const std::string& label, const std::string& currentValue) -> std::vector<std::string> {
            std::vector<std::string> result;

            if (!parameters.HasLabel(label.c_str())){
                result.push_back(currentValue);
                return result;
            }

            const auto& array = parameters[label.c_str()].Array();
            if (array.Length() == 0){
                result.push_back(currentValue);
                return result;
            }

            for (uint16_t i = 0; i < array.Length(); ++i) {
                const std::string val = array[i].String();
                if (val == "Current" || val == "Global" || val == "none") {
                    result.push_back(currentValue);
                } else {
                    result.push_back(val);
                }
            }
            return result;
        };

        // Resolve all
        const auto resolvedPicModes = resolveParam("pictureMode", curPicMode);
        const auto resolvedFormats  = resolveParam("videoFormat", curFormat);
        const auto resolvedSources  = resolveParam("videoSource", curSource);


        // Check if current combination exists in resolved sets
        for (const auto& pm : resolvedPicModes) {
            if (pm != curPicMode) continue;

            for (const auto& fmt : resolvedFormats) {
                if (fmt != curFormat) continue;

                for (const auto& src : resolvedSources) {
                    if (src == curSource) {
                         tvContextCaps_t* caps = getCapsForParam(paramName);
                         if (!caps) {
                              LOGERR("No caps found for param: %s", paramName.c_str());
                              return false;
                         }
                         for (size_t i = 0; i < caps->num_contexts; ++i) {
                            const tvConfigContext_t& ctx = caps->contexts[i];
                            std::string capPicMode = convertPictureIndexToStringV2(ctx.pq_mode);
                            std::string capSource  = convertSourceIndexToStringV2(ctx.videoSrcType);
                            std::string capFormat  = convertVideoFormatToStringV2(ctx.videoFormatType);
                            if ((capPicMode == curPicMode) &&
                                (capSource == curSource) &&
                                (capFormat == curFormat))
                            {
                                // Log the matched combination
                                LOGINFO("isSetRequiredForParam: matched combination - pictureMode: %s, videoFormat: %s, videoSource: %s",
                                        pm.c_str(), fmt.c_str(), src.c_str());
                                return true;
                            }
                        }
                    }
                }
            }
        }

        return false;
    }
    std::string AVOutputTV::getCMSNameFromEnum(tvDataComponentColor_t colorEnum)
    {
        switch (colorEnum) {
            case tvDataColor_RED:     return "Red";
            case tvDataColor_GREEN:   return "Green";
            case tvDataColor_BLUE:    return "Blue";
            case tvDataColor_CYAN:    return "Cyan";
            case tvDataColor_YELLOW:  return "Yellow";
            case tvDataColor_MAGENTA: return "Magenta";
            default:                  return "Unknown";
        }
    }
    std::vector<tvConfigContext_t> AVOutputTV::getValidContextsFromParameters(
        const JsonObject& parameters,
        const std::string& tr181ParamName,
        const std::string& action,
        int value)
    {
        std::vector<tvConfigContext_t> validContexts;
        if (action == "set" && !isParamValueSupported(tr181ParamName, value)) {
            return validContexts;
        }

        JsonObject contextParameters;
        for (const char* key : {"pictureMode", "videoSource", "videoFormat"}) {
            if (!parameters.HasLabel(key)) {
                continue;
            }

            if (parameters[key].Content() == JsonValue::type::ARRAY) {
                const JsonArray& values = parameters[key].Array();
                for (uint32_t i = 0; i < values.Length(); ++i) {
                    if (values[i].Content() != JsonValue::type::STRING) {
                        LOGERR("%s: %s values must be strings", __FUNCTION__, key);
                        return validContexts;
                    }
                }
                contextParameters[key] = values;
            } else if (action == "sync" &&
                       parameters[key].Content() == JsonValue::type::STRING) {
                JsonArray singleValue;
                singleValue.Add(parameters[key].String());
                contextParameters[key] = singleValue;
            } else {
                LOGERR("%s: %s must be an array", __FUNCTION__, key);
                return validContexts;
            }
        }

        tvContextCaps_t* caps = getCapsForParam(tr181ParamName);

        if (caps == nullptr || caps->contexts == nullptr) {
            LOGWARN("Caps or contexts is null for parameter: %s", tr181ParamName.c_str());
            return validContexts;
        }

        // Create a hash set of available contexts for O(1) lookup instead of O(n) linear search
        std::unordered_set<std::string> availableContextsSet;
        for (size_t i = 0; i < caps->num_contexts; ++i) {
            const auto& ctx = caps->contexts[i];
            std::string key = std::to_string(ctx.pq_mode) + "_" +
                            std::to_string(ctx.videoFormatType) + "_" +
                            std::to_string(ctx.videoSrcType);
            availableContextsSet.insert(key);
        }

        JsonArray pqmodeArray = getJsonArrayIfArray(contextParameters, "pictureMode");
        JsonArray sourceArray = getJsonArrayIfArray(contextParameters, "videoSource");
        JsonArray formatArray = getJsonArrayIfArray(contextParameters, "videoFormat");

        std::vector<tvPQModeIndex_t> pqModes = extractPQModes(contextParameters);
        std::vector<tvVideoSrcType_t> sources = extractVideoSources(contextParameters);
        std::vector<tvVideoFormatType_t> formats = extractVideoFormats(contextParameters);

        if ((!isGlobalParam(pqmodeArray) && pqModes.size() != pqmodeArray.Length()) ||
            (!isGlobalParam(sourceArray) && sources.size() != sourceArray.Length()) ||
            (!isGlobalParam(formatArray) && formats.size() != formatArray.Length())) {
            LOGERR("%s: Failed to resolve every requested context value", __FUNCTION__);
            return validContexts;
        }

        // Handle global parameters - collect unique values to avoid duplicates
        std::unordered_set<tvPQModeIndex_t> pqModeSet(pqModes.begin(), pqModes.end());
        std::unordered_set<tvVideoSrcType_t> sourceSet(sources.begin(), sources.end());
        std::unordered_set<tvVideoFormatType_t> formatSet(formats.begin(), formats.end());

        std::unordered_set<tvPQModeIndex_t> supportedPQModes;
        std::unordered_set<tvVideoSrcType_t> supportedSources;
        std::unordered_set<tvVideoFormatType_t> supportedFormats;
        for (size_t i = 0; i < caps->num_contexts; ++i) {
            supportedPQModes.insert(caps->contexts[i].pq_mode);
            supportedSources.insert(caps->contexts[i].videoSrcType);
            supportedFormats.insert(caps->contexts[i].videoFormatType);
        }

        if (isGlobalParam(pqmodeArray)) {
            pqModeSet.insert(supportedPQModes.begin(), supportedPQModes.end());
        }
        if (isGlobalParam(sourceArray)) {
            sourceSet.insert(supportedSources.begin(), supportedSources.end());
        }
        if (isGlobalParam(formatArray)) {
            formatSet.insert(supportedFormats.begin(), supportedFormats.end());
        }

        for (const auto& pq : pqModeSet) {
            if (supportedPQModes.find(pq) == supportedPQModes.end()) {
                LOGERR("%s: Unsupported pictureMode context value: %d", __FUNCTION__, pq);
                return {};
            }
        }
        for (const auto& source : sourceSet) {
            if (supportedSources.find(source) == supportedSources.end()) {
                LOGERR("%s: Unsupported videoSource context value: %d", __FUNCTION__, source);
                return {};
            }
        }
        for (const auto& format : formatSet) {
            if (supportedFormats.find(format) == supportedFormats.end()) {
                LOGERR("%s: Unsupported videoFormat context value: %d", __FUNCTION__, format);
                return {};
            }
        }

        if (pqModeSet.empty() || sourceSet.empty() || formatSet.empty()) {
            LOGWARN("One or more parameter sets are empty: PQModes[%zu], Sources[%zu], Formats[%zu]",
                    pqModeSet.size(), sourceSet.size(), formatSet.size());
            return validContexts;
        }

        std::unordered_set<std::string> seenContexts;
        validContexts.reserve(pqModeSet.size() * sourceSet.size() * formatSet.size()); // Pre-allocate memory

        // Generate contexts and check validity in single pass
        for (const auto& pq : pqModeSet) {
            for (const auto& fmt : formatSet) {
                for (const auto& src : sourceSet) {
                    std::string contextKey = std::to_string(pq) + "_" +
                                        std::to_string(fmt) + "_" +
                                        std::to_string(src);

                    if (seenContexts.find(contextKey) != seenContexts.end()) {
                        continue;
                    }

                    if (availableContextsSet.find(contextKey) != availableContextsSet.end()) {
                        tvConfigContext_t testCtx = { pq, fmt, src };
                        validContexts.push_back(testCtx);
                        seenContexts.insert(contextKey);
                    }
                }
            }
        }

        // Sort only if we have results to sort
        if (!validContexts.empty()) {
            std::sort(validContexts.begin(), validContexts.end(),
                    [](const tvConfigContext_t& a, const tvConfigContext_t& b) {
                return std::tie(a.pq_mode, a.videoFormatType, a.videoSrcType) <
                    std::tie(b.pq_mode, b.videoFormatType, b.videoSrcType);
            });
        }

        return validContexts;
    }


    void AVOutputTV::paramUpdateWorker()
    {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(queueMutex);
                // Wait until work is available OR stop is requested
                queueCondition.wait(lock, [this] {
                    return !paramUpdateQueue.empty() || shouldStopWorker;
                });

                // Exit only when stop requested AND no pending work
                if (shouldStopWorker && paramUpdateQueue.empty()) {
                    break;
                }

                // Fetch next task
                task = std::move(paramUpdateQueue.front());
                paramUpdateQueue.pop();
            }

            // Execute task outside lock
            try {
                task();
            } catch (const std::exception& e) {
                LOGERR("%s: Worker task exception: %s", __FUNCTION__, e.what());
            } catch (...) {
                LOGERR("%s: Worker task unknown exception", __FUNCTION__);
            }
        }
    }

    int AVOutputTV::updateAVoutputTVParamV2(std::string action, std::string tr181ParamName,
            const JsonObject& parameters,
            tvPQParameterIndex_t pqParamIndex, int level)
    {

        std::vector<tvConfigContext_t> validContexts =
            getValidContextsFromParameters(parameters, tr181ParamName, action, level);
        if (validContexts.empty()) {
            LOGWARN("%s: No valid contexts found for parameters", __FUNCTION__);
            return (int)tvERROR_GENERAL;
        }

        if (validContexts.size() == 1) {
            return updateAVoutputTVParamV2Implementation(
                action, tr181ParamName, parameters, pqParamIndex, level, validContexts);
        }

        // Resolve the current context the same way isSetRequiredForParam() does, so the
        // immediately persisted tuple is always the one the HAL was just applied to.
        const std::string curPicMode = getCurrentPictureModeAsString();
        const std::string curSource  = getCurrentVideoSourceAsString();
        const std::string curFormat  = getCurrentVideoFormatAsString();

        std::vector<tvConfigContext_t> immediateContexts;
        std::vector<tvConfigContext_t> queuedContexts;
        queuedContexts.reserve(validContexts.size());
        for (const auto& context : validContexts) {
            if (immediateContexts.empty() &&
                convertPictureIndexToStringV2(context.pq_mode) == curPicMode &&
                convertSourceIndexToStringV2(context.videoSrcType) == curSource &&
                convertVideoFormatToStringV2(context.videoFormatType) == curFormat) {
                immediateContexts.push_back(context);
            } else {
                queuedContexts.push_back(context);
            }
        }

        if (!immediateContexts.empty()) {
            LOGINFO("%s: Executing current context immediately %s pictureMode: %s, videoFormat: %s, videoSource: %s (queued: %zu)",
                __FUNCTION__, tr181ParamName.c_str(), curPicMode.c_str(), curFormat.c_str(), curSource.c_str(), queuedContexts.size());
            const int ret = updateAVoutputTVParamV2Implementation(
                action, tr181ParamName, parameters, pqParamIndex, level, immediateContexts);

            if (queuedContexts.empty()) {
                return ret;
            }

            std::lock_guard<std::mutex> lock(queueMutex);
            paramUpdateQueue.push([this, action, tr181ParamName, parameters, pqParamIndex, level, queuedContexts]() {
                updateAVoutputTVParamV2Implementation(
                    action, tr181ParamName, parameters, pqParamIndex, level, queuedContexts);
            });
            queueCondition.notify_one();

            return ret;
        }

        LOGINFO("%s: Current context not in request for %s (pictureMode: %s, videoFormat: %s, videoSource: %s); queuing all %zu contexts",
            __FUNCTION__, tr181ParamName.c_str(), curPicMode.c_str(), curFormat.c_str(), curSource.c_str(), validContexts.size());
        std::lock_guard<std::mutex> lock(queueMutex);
        paramUpdateQueue.push([this, action, tr181ParamName, parameters, pqParamIndex, level, validContexts]() {
            updateAVoutputTVParamV2Implementation(
                action, tr181ParamName, parameters, pqParamIndex, level, validContexts);
        });
        queueCondition.notify_one();
        return 0;
    }

    int AVOutputTV::updateAVoutputTVParamV2Implementation(std::string action, std::string tr181ParamName,
        const JsonObject& parameters,
        tvPQParameterIndex_t pqParamIndex,int level,
        const std::vector<tvConfigContext_t>& validContexts)
    {

        LOGINFO("Entry %s: Action: %s, Param: %s, Level: %d", __FUNCTION__, action.c_str(), tr181ParamName.c_str(), level);

        int ret = 0;
        const bool isSet = (action == "set");
        const bool isReset = (action == "reset");
        const bool isSync = (action == "sync");

        std::vector<std::string> colors, components;

        LOGINFO("%s: Number of validContexts = %zu", __FUNCTION__, validContexts.size());

        if (validContexts.empty()) {
            LOGWARN("%s: No valid contexts found for parameters", __FUNCTION__);
            return (int)tvERROR_GENERAL;
        }
        if (tr181ParamName == "CMS") {
            if ( isReset )
            {
                JsonArray colorArray = getJsonArrayIfArray(parameters, "color");
                JsonArray componentArray = getJsonArrayIfArray(parameters, "component");

                for (size_t i = 0; i < colorArray.Length(); ++i)
                    colors.emplace_back(colorArray[i].String());

                for (size_t i = 0; i < componentArray.Length(); ++i)
                    components.emplace_back(componentArray[i].String());
            }
            else if( isSet)
            {
                colors.emplace_back(parameters.HasLabel("color") ? parameters["color"].String() : "");
                components.emplace_back(parameters.HasLabel("component") ? parameters["component"].String() : "");
            }
            else if(isSync)
            {
                colors = m_cmsColorList;
                components = m_cmsComponentList;
            }

            if (colors.empty())
            {
                colors.push_back("Global");
            }
            if (components.empty())
            {
                components.push_back("Global");
            }

            if (colors.size() == 1 && colors[0] == "Global")
                colors = m_cmsColorList;

            if (components.size() == 1 && components[0] == "Global")
                components = m_cmsComponentList;

            for (const auto& ctx : validContexts) {
                for (const auto& colorStr : colors) {
                    for (const auto& componentStr : components) {

                        tvPQParameterIndex_t pqIndex;
                        if (convertCMSParamToPQEnum(componentStr, colorStr, pqIndex) != 0) {
                            LOGERR("%s: convertCMSParamToPQEnum failed for color: %s, component: %s",
                                __FUNCTION__, colorStr.c_str(), componentStr.c_str());
                            ret |= 1;
                            continue;
                        }
                        tvDataComponentColor_t colorValue = tvDataColor_NONE;
                        if ( getCMSColorEnumFromString(colorStr, colorValue ) == -1 ) {
                            LOGERR("%s : getCMSColorEnumFromString failed for color: %s", __FUNCTION__, colorStr.c_str());
                            ret |= 2;
                            continue;
                        }
                        tvComponentType_t componentValue;
                        if ( getCMSComponentEnumFromString(componentStr, componentValue ) == -1 ) {
                            LOGERR("%s : getCMSComponentEnumFromString failed for component: %s", __FUNCTION__, componentStr.c_str());
                            ret |= 4;
                            continue;
                        }
                        if (std::find(m_cmsColorList.begin(), m_cmsColorList.end(), colorStr) == m_cmsColorList.end()) {
                            LOGERR("%s: Color '%s' is not supported as per capabilities", __FUNCTION__, colorStr.c_str());
                            ret |= 8;
                            continue;
                        }
                        if (std::find(m_cmsComponentList.begin(), m_cmsComponentList.end(), componentStr) == m_cmsComponentList.end()) {
                            LOGERR("%s: Component '%s' is not supported as per capabilities", __FUNCTION__, componentStr.c_str());
                            ret |= 16;
                            continue;
                        }
                        paramIndex_t paramIndex;
                        paramIndex.sourceIndex = static_cast<uint8_t>(ctx.videoSrcType);
                        paramIndex.pqmodeIndex = static_cast<uint8_t>(ctx.pq_mode);
                        paramIndex.formatIndex = static_cast<uint8_t>(ctx.videoFormatType);
                        paramIndex.componentIndex = static_cast<uint8_t>(componentValue);
                        paramIndex.colorIndex = static_cast<uint8_t>(colorValue);
                        paramIndex.colorTempIndex = 0;
                        paramIndex.controlIndex = 0;
                        int value = 0;
                        if (isReset) {
                            ret |= updateAVoutputTVParamToHALV2(tr181ParamName, paramIndex, 0, false);
                            level = 0;
                        }

                        if (isSync || isReset) {
                            if (getLocalparam(tr181ParamName, paramIndex, value, pqIndex, isSync) == 0) {
                                level = value;
                            } else {
                                continue;
                            }
                        }
                        ret |= SaveCMS(static_cast<tvVideoSrcType_t>(paramIndex.sourceIndex),
                                    paramIndex.pqmodeIndex,
                                    static_cast<tvVideoFormatType_t>(paramIndex.formatIndex),
                                    static_cast<tvComponentType_t>(paramIndex.componentIndex),
                                    static_cast<tvDataComponentColor_t>(paramIndex.colorIndex),
                                    level);

                        if (isSet) {
                            ret |= updateAVoutputTVParamToHALV2(tr181ParamName, paramIndex, level, true);
                        }
                    }
                }
            }
            LOGINFO("Exit: %s, Return Value: %d", __FUNCTION__, ret);
            return (ret < 0) ? -1 : 0;
        }
        else if (tr181ParamName == "WhiteBalance") {
            std::string colorStr =
                parameters.HasLabel("color") ? parameters["color"].String() : "";

            std::string controlStr =
                parameters.HasLabel("control") ? parameters["control"].String() : "";

            std::string colorTempStr =
                parameters.HasLabel("colorTemperature") ? parameters["colorTemperature"].String() : "";

            std::vector<std::string> colors, controls, colorTemps;

            if (colorStr.empty() || colorStr == "Global")
                colors = m_wbColorList;
            else
                colors.push_back(colorStr);

            if (controlStr.empty() || controlStr == "Global")
                controls = m_wbControlList;
            else
                controls.push_back(controlStr);

            if (colorTempStr.empty() || colorTempStr == "Global")
                colorTemps = m_wbColorTempList;
            else
                colorTemps.push_back(colorTempStr);

            for (const auto& ctx : validContexts) {
                for (const auto& colorTempStr : colorTemps) {
                    tvColorTemp_t colorTemp;
                    if (getColorTempEnumFromString(colorTempStr, colorTemp) != 0) {
                        LOGERR("%s: Invalid colorTemp %s", __FUNCTION__, colorTempStr.c_str());
                        continue;
                    }

                    for (const auto& controlStr : controls) {
                        tvWBControl_t control;
                        if (getWBControlEnumFromString(controlStr, control) != 0) {
                            LOGERR("%s: Invalid control %s", __FUNCTION__, controlStr.c_str());
                            continue;
                        }

                        for (const auto& colorStr : colors) {
                            if (!isWBParamSupported(colorStr, controlStr, colorTempStr)) {
                                LOGERR("%s: WB params not supported by caps (%s/%s/%s)", __FUNCTION__,
                                       colorTempStr.c_str(), colorStr.c_str(), controlStr.c_str());
                                continue;
                            }
                            tvWBColor_t color;
                            if (getWBColorEnumFromString(colorStr, color) != 0) {
                                LOGERR("%s: Invalid color %s", __FUNCTION__, colorStr.c_str());
                                continue;
                            }
                            paramIndex_t paramIndex {
                                .sourceIndex     = static_cast<uint8_t>(ctx.videoSrcType),
                                .pqmodeIndex     = static_cast<uint8_t>(ctx.pq_mode),
                                .formatIndex     = static_cast<uint8_t>(ctx.videoFormatType),
                                .colorIndex      = static_cast<uint8_t>(color),
                                .componentIndex  = 0,
                                .colorTempIndex  = static_cast<uint8_t>(colorTemp),
                                .controlIndex    = static_cast<uint8_t>(control)
                            };
                            if (isReset) {
                                ret |= updateAVoutputTVParamToHALV2(tr181ParamName, paramIndex, 0, false);
                            }
                            int persisted = 0;
                            if (isSync || isReset) {
                                if (getLocalparam(tr181ParamName, paramIndex, persisted, PQ_PARAM_WB_GAIN_RED/*dummy*/, isSync) == 0) {
                                    level = persisted;
                                } else {
                                    LOGINFO("WB sync skip: no persisted value (%s/%s/%s)",
                                                                    colorTempStr.c_str(),
                                                                    colorStr.c_str(),
                                                                    controlStr.c_str());
                                    continue;
                                }
                            }

                            // Validate value range
                            if (controlStr == "Gain" && (level < m_minWBGain || level > m_maxWBGain)) {
                                LOGWARN("%s: Gain value %d out of range for %s/%s", __FUNCTION__, level, colorStr.c_str(), controlStr.c_str());
                                continue;
                            }
                            if (controlStr == "Offset" && (level < m_minWBOffset || level > m_maxWBOffset)) {
                                LOGWARN("%s: Offset value %d out of range for %s/%s", __FUNCTION__, level, colorStr.c_str(), controlStr.c_str());
                                continue;
                            }

                            // Save and apply
                            ret |= Save2PointWB(static_cast<tvVideoSrcType_t>(paramIndex.sourceIndex),
                                                paramIndex.pqmodeIndex,
                                                static_cast<tvVideoFormatType_t>(paramIndex.formatIndex),
                                                colorTemp, color, control, level);

                            if (isSet) {
                                LOGINFO("WB SET persist: src=%d pq=%d fmt=%d colorTemp=%s color=%s control=%s level=%d",
                                        paramIndex.sourceIndex,
                                        paramIndex.pqmodeIndex,
                                        paramIndex.formatIndex,
                                        colorTempStr.c_str(),
                                        colorStr.c_str(),
                                        controlStr.c_str(),
                                        level);

                                ret |= updateAVoutputTVParamToHALV2(tr181ParamName, paramIndex, level, true);
                            }
                        }
                    }
                }
            }

            LOGINFO("Exit: %s WhiteBalance handling done, ret=%d", __FUNCTION__, ret);
            return (ret < 0) ? -1 : 0;
        }
        for (const auto& ctx : validContexts)
        {
            paramIndex_t paramIndex {
            .sourceIndex = static_cast<uint8_t>(ctx.videoSrcType),
            .pqmodeIndex = static_cast<uint8_t>(ctx.pq_mode),
            .formatIndex = static_cast<uint8_t>(ctx.videoFormatType)
            };
            std::string pqStr = pqModeMap.count(ctx.pq_mode) ? pqModeMap.at(ctx.pq_mode) : std::to_string(ctx.pq_mode);
            std::string fmtStr = videoFormatMap.count(ctx.videoFormatType) ? videoFormatMap.at(ctx.videoFormatType) : std::to_string(ctx.videoFormatType);
            std::string srcStr = videoSrcMap.count(ctx.videoSrcType) ? videoSrcMap.at(ctx.videoSrcType) : std::to_string(ctx.videoSrcType);

            if (isSet)
            {
                ret |= updateAVoutputTVParamToHALV2(tr181ParamName, paramIndex, level, true);
            }
            else
            {
                if (isReset)
                {
                    ret |= updateAVoutputTVParamToHALV2(tr181ParamName, paramIndex, level, false);
                }
                if(getLocalparam(tr181ParamName,paramIndex,level,pqParamIndex,isSync))
                {
                    continue;
                }
            }
            switch (pqParamIndex)
            {
                case PQ_PARAM_BRIGHTNESS:
                    ret |= SaveBrightness((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_CONTRAST:
                    ret |= SaveContrast((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_SHARPNESS:
                    ret |= SaveSharpness((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_HUE:
                    ret |= SaveHue((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_SATURATION:
                    ret |= SaveSaturation((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_COLOR_TEMPERATURE:
                    ret |= SaveColorTemperature((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvColorTemp_t)level);
                    break;
                case PQ_PARAM_BACKLIGHT:
                    ret |= SaveBacklight((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_DIMMINGMODE:
                    ret |= SaveTVDimmingMode((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDimmingMode_t)level);
                    break;
                case PQ_PARAM_LOWLATENCY_STATE:
                    ret |= SaveLowLatencyState((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,level);
                    break;
                case PQ_PARAM_DOLBY_MODE:
                    ret |= SaveTVDolbyVisionMode((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDolbyMode_t)level);
                    break;
                case PQ_PARAM_ASPECT_RATIO:
                    ret |= SaveAspectRatio((tvVideoSrcType_t)paramIndex.sourceIndex, paramIndex.pqmodeIndex,(tvVideoFormatType_t)paramIndex.formatIndex,(tvDisplayMode_t)level);
                    break;
                case PQ_PARAM_PRECISION_DETAIL:
                    ret |= SetPrecisionDetail((tvVideoSrcType_t)paramIndex.sourceIndex,
                                            (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                            (tvVideoFormatType_t)paramIndex.formatIndex,
                                            level);
                    break;

                case PQ_PARAM_LOCAL_CONTRAST_ENHANCEMENT:
                    ret |= SetLocalContrastEnhancement((tvVideoSrcType_t)paramIndex.sourceIndex,
                                                    (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                                    (tvVideoFormatType_t)paramIndex.formatIndex,
                                                    level);
                    break;

                case PQ_PARAM_MPEG_NOISE_REDUCTION:
                    ret |= SetMPEGNoiseReduction((tvVideoSrcType_t)paramIndex.sourceIndex,
                                                (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                                (tvVideoFormatType_t)paramIndex.formatIndex,
                                                level);
                    break;

                case PQ_PARAM_DIGITAL_NOISE_REDUCTION:
                    ret |= SetDigitalNoiseReduction((tvVideoSrcType_t)paramIndex.sourceIndex,
                                                    (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                                    (tvVideoFormatType_t)paramIndex.formatIndex,
                                                    level);
                    break;

                case PQ_PARAM_AI_SUPER_RESOLUTION:
                    ret |= SetAISuperResolution((tvVideoSrcType_t)paramIndex.sourceIndex,
                                                (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                                (tvVideoFormatType_t)paramIndex.formatIndex,
                                                level);
                    break;

                case PQ_PARAM_MEMC:
                    ret |= SetMEMC((tvVideoSrcType_t)paramIndex.sourceIndex,
                                (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                (tvVideoFormatType_t)paramIndex.formatIndex,
                                level);
                    break;
                case PQ_PARAM_SDR_GAMMA:
                    ret |= SetSdrGamma((tvVideoSrcType_t)paramIndex.sourceIndex,
                                (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                static_cast<tvSdrGamma_t>(level));
                    break;
                case PQ_PARAM_BACKLIGHT_MODE:
                    ret |= SaveBacklightMode((tvVideoSrcType_t)paramIndex.sourceIndex,
                                            (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                            (tvVideoFormatType_t)paramIndex.formatIndex,
                                            static_cast<tvBacklightMode_t>(level));
                    break;
                case PQ_PARAM_BACKLIGHT_DIMMINGLEVEL:
                    ret |= SetBacklightDimmingLevel((tvVideoSrcType_t)paramIndex.sourceIndex,
                                (tvPQModeIndex_t)paramIndex.pqmodeIndex,
                                (tvVideoFormatType_t)paramIndex.formatIndex,
                                level);
                    break;
                case PQ_PARAM_HDR10_MODE:
                case PQ_PARAM_HLG_MODE:
                case PQ_PARAM_LDIM:
                case PQ_PARAM_LOCALDIMMING_LEVEL:


                    break;

                default:
                    // Prevent compiler warning for unhandled enums
                    LOGWARN("Unhandled PQ parameter index: %d", pqParamIndex);
                    break;
            }
        }
        LOGINFO("Exit: %s, Return Value: %d", __FUNCTION__, ret);
        return ret;
    }

	int AVOutputTV::ReadCapablitiesFromConf(std::string param, capDetails_t& info)
    {
        int ret = 0;

        /*Consider User WhiteBalance as CustomWhiteBalance
        To avoid clash with Factory WhiteBalance Calibration capablities*/

        if ( param == "WhiteBalance") {
            param = "CustomWhiteBalance";
        } else if ( param == "AutoBacklightMode") {
            param = "BacklightControl";
        } else if ( param == "ZoomMode") {
            param = "AspectRatio";
        } else if ( param == "ColorTemp") {
            param = "ColorTemperature";
        }

        try {
            CIniFile inFile(CAPABILITY_FILE_NAME);
            std::string configString;

            if(param == "CMS")
            {
                configString = param + ".color";
                info.color = inFile.Get<std::string>(configString);

                configString = param + ".component";
                info.component = inFile.Get<std::string>(configString);
            }

            if(param == "CustomWhiteBalance")
            {
                configString = param + ".color";
                info.color = inFile.Get<std::string>(configString);

                configString = param + ".control";
                info.control = inFile.Get<std::string>(configString);

                configString = param + ".ColorTemperature";
                info.colorTemperature = inFile.Get<std::string>(configString);
            }

            if ( (param == "ColorTemperature") || (param == "DimmingMode") ||
                 ( param == "BacklightControl") || (param == "DolbyVisionMode") ||
                 (param == "AspectRatio") ||
                 (param == "PictureMode") || (param == "VideoSource") || (param == "VideoFormat") ||
                 (param == "VideoFrameRate") || (param == "HDRMode") ) {
                configString =  param + ".range";
                info.range = inFile.Get<std::string>(configString);
                printf(" String Range info : %s\n",info.range.c_str() );
            } else if ( (param == "CMS" ))  {
                configString.clear();
                configString = param + ".range_Saturation_from";
                info.range = inFile.Get<std::string>(configString);
                configString = param + ".range_Saturation_to";
                info.range += ","+inFile.Get<std::string>(configString);

                configString = param + ".range_Hue_from";
                info.range += ","+inFile.Get<std::string>(configString);
                configString = param + ".range_Hue_to";
                info.range += ","+inFile.Get<std::string>(configString);

                configString = param + ".range_Luma_from";
                info.range += ","+inFile.Get<std::string>(configString);
                configString = param + ".range_Luma_to";
                info.range += ","+inFile.Get<std::string>(configString);
            } else if ( (param == "CustomWhiteBalance")) {
                configString = param + ".range_Gain_from";
                info.range = inFile.Get<std::string>(configString);
                configString = param + ".range_Gain_to";
                info.range += ","+inFile.Get<std::string>(configString);

                configString = param + ".range_Offset_from";
                info.range += ","+inFile.Get<std::string>(configString);
                configString = param + ".range_Offset_to";
                info.range += ","+inFile.Get<std::string>(configString);
            } else {
                configString = param + ".range_from";
                info.range = inFile.Get<std::string>(configString);
                configString = param + ".range_to";
                info.range += ","+inFile.Get<std::string>(configString);
                printf(" Integer Range Info : %s\n",info.range.c_str() );
            }

            if ((param == "VideoSource") || (param == "PictureMode") || (param == "VideoFormat") ) {
                configString.clear();
                configString = param + ".index";
                info.index = inFile.Get<std::string>(configString);
                printf("Index value %s\n", info.index.c_str());
            }

            configString.clear();
            configString = param + ".pqmode";
            info.pqmode = inFile.Get<std::string>(configString);
            configString = param + ".format";
            info.format = inFile.Get<std::string>(configString);
            configString = param + ".source";
            info.source = inFile.Get<std::string>(configString);
            configString = param + ".platformsupport";
            info.isPlatformSupport = inFile.Get<std::string>(configString);
            LOGINFO(" param : %s platform support : %s\n", param.c_str(), info.isPlatformSupport.c_str() );
            ret = 0;
        }
        catch(const boost::property_tree::ptree_error &e) {
            printf("%s: error %s::config table entry not found in ini file\n",__FUNCTION__,e.what());
            ret = -1;
        }
        return ret;
   }
   bool AVOutputTV::checkCMSColorAndComponentCapability(const std::string capValue, const std::string inputValue) {
        // Parse capValue into a set
        std::set<std::string> capSet;
        std::istringstream capStream(capValue);
        std::string token;

        while (std::getline(capStream, token, ',')) {
            capSet.insert(token);
        }

        // Parse inputValue and check if each item exists in the set
        std::istringstream inputStream(inputValue);
        while (std::getline(inputStream, token, ',')) {
            if (capSet.find(token) == capSet.end()) {
                return false;
            }
        }
        return true;
    }

} //namespace Plugin
} //namespace WPEFramework