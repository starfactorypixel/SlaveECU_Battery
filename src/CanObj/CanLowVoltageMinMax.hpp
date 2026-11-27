#pragma once
#include <inttypes.h>
#include <CanObjectBase.h>

// Данный объект реализует информационный параметр, который отправляется по request, timer, event

class CanLowVoltageMinMax : public CANObjectBase
{
	static constexpr uint8_t group_count = 2;
	
	struct __attribute__((packed)) request_t { uint8_t fId; };
	struct __attribute__((packed)) timer_t { uint8_t fId = CAN_FUNC_TIMER_NORMAL; uint8_t min_num; uint16_t min_mv; uint8_t max_num; uint16_t max_mv; };
	struct __attribute__((packed)) event_ok_t { uint8_t fId = CAN_FUNC_EVENT_OK; uint8_t min_num; uint16_t min_mv; uint8_t max_num; uint16_t max_mv; };
	
	using function_classifier_t = uint8_t (*)(uint8_t idx, uint16_t value);
	
	public:

		CanLowVoltageMinMax(can_object_id_t id, uint16_t timer, const uint8_t *min_num, const uint16_t *min_mv, const uint8_t *max_num, const uint16_t *max_mv) : CANObjectBase(id), 
			_nums_ptr{min_num, max_num}, _mv_ptr{min_mv, max_mv}
		{           
			this->SetTimerPeriod(timer);
			
			return;
		}

		void SetValueClassifier(function_classifier_t function)
		{
			_FuncClassifier = function;
			
			return;
		}
		
	protected:
		virtual void OnTick(uint32_t time) noexcept override
		{
			return;
		}

		virtual void OnProcessFrame(can_frame_t &can_frame) noexcept override
		{
			uint8_t fId = can_frame.raw_data[0];
			switch(fId)
			{
				case CAN_FUNC_REQUEST_IN:
				{
					event_ok_t answer = {};
					answer.min_num = *_nums_ptr[0];
					answer.min_mv  = *_mv_ptr[0];
					answer.max_num = *_nums_ptr[1];
					answer.max_mv  = *_mv_ptr[1];
					this->SendFrame((uint8_t *)&answer, sizeof(answer));
					
					break;
				}
			}

			return;
		}

		virtual void OnTimer() noexcept override
		{
			timer_t answer = {};
			if(_FuncClassifier != nullptr)
			{
				for(uint8_t i = 0; i < group_count; ++i)
				{
					const uint16_t val = *_mv_ptr[i];
					uint8_t fId = _FuncClassifier(i, val);
					if(fId > answer.fId)
						answer.fId = fId;
				}
			}
			answer.min_num = *_nums_ptr[0];
			answer.min_mv  = *_mv_ptr[0];
			answer.max_num = *_nums_ptr[1];
			answer.max_mv  = *_mv_ptr[1];
			this->SendFrame((uint8_t *)&answer, sizeof(answer));

			return;
		}
		
	private:
		
		const uint8_t *_nums_ptr[group_count];
		const uint16_t *_mv_ptr[group_count];
		function_classifier_t _FuncClassifier = nullptr;
};
