#include "Helpers.h"

namespace gui
{
    bool InputSampleIndex(int &sampleIndex, int &samplesPerRow, int numSamples)
    {
        bool res = false;
        if(ImGui::InputInt("##currentsampleindex", &sampleIndex))
        {
           res = true;
           if(sampleIndex < 0)
            sampleIndex = 0;
           if(sampleIndex+samplesPerRow >= numSamples)
                samplesPerRow = numSamples-sampleIndex;            
        }
        return res;
    }

    bool InputSamplesPerRow(int &sampleIndex, int &samplesPerRow, int numSamples)
    {
        bool res = false;
        if(ImGui::InputInt("##numsamplesperrow", &samplesPerRow))
        {
            res = true;
            if(sampleIndex+samplesPerRow >= numSamples)
                sampleIndex = numSamples-samplesPerRow;
            if(sampleIndex < 0)
            {
                sampleIndex = 0;
                samplesPerRow = numSamples;
            }
            if(samplesPerRow<1)
                samplesPerRow = 1;                             
        }
        return res;
    }

    bool InputStrAndEvaluateToInt(const char *label, std::string &value)
    {
        bool res = false;
        std::string backup = value;        
        bool evaluate = false;
        double dresult = 0.0;        
        if(ImGui::InputText(label, &value))        
        {
            evaluate = true;
            res = true;
        }
        if(evaluate)
        {            
            expression_t expression;
            parser_t parser;

            if (parser.compile(value,expression))
            {
                dresult= expression.value();
                //std::cout << "Result was " << dresult << std::endl;
                int result = static_cast<int>(dresult);
                value = std::to_string(result);
                //printf("Result: %19.15 \n",dresult);
            }
            else
            {
                //printf("Error in expression. \n");
                value = backup;
            }                
        }        
        return res;
    }

    bool InputStrAndEvaluateToDouble(const char *label, std::string &value)
    {
        bool res = false;
        std::string backup = value;        
        bool evaluate = false;
        double result = 0.0;        
        if(ImGui::InputText(label, &value))        
        {
            evaluate = true;
            res = true;
        }
        if(evaluate)
        {            
            expression_t expression;
            parser_t parser;

            if (parser.compile(value,expression))
            {
                result= expression.value();                
                value = std::to_string(result);             
            }
            else
            {                
                value = backup;
            }                
        }        
        return res;
    }

    std::string formatSIValue(double value, unsigned int decimals)
    {
        std::map<int, std::string> prefixes =
        {
            {  9,   "G" },
            {  6,   "M" },
            {  3,   "k" },
            {  0,   ""  },
            { -3,   "m" },
            { -6,   "u" },
            { -9,   "n" },
        };

        bool isNegative = (value < 0.0f) ? true: false;

        if(isNegative) value = value * -1.0f;

        int power = 0;
        while (value < 1.0f && power > -9)
        {
            value *= 1e3;
            power -= 3;
        }
        while (value >= 1e3 && power < 9)
        {
            value *= 1e-3;
            power += 3;
        }

        if(isNegative) value = value * -1.0f;
        
        std::ostringstream streamObj;
        // Set Fixed -Point Notation
        streamObj << std::fixed;
        // Set precision
        streamObj << std::setprecision(decimals);
        //Add double to stream
        streamObj << value;

        return streamObj.str() + prefixes[power];
    }


    bool isNumber(const std::string& s)
    {
        try
        {
            std::stod(s);
        }
        catch(...)
        {
            return false;
        }
        return true;
    }

} // namespace gui
