#pragma once
#include <inttypes.h>
#include <CUtils.h>
#include <BMSDeviceInterface.h>
#include <drivers/BMSAnt_Data.h>

class BMSAnt : public BMSDeviceInterface
{
	static constexpr uint8_t REQUEST_TRY_MAX = 3;
	using callback_ready_t = void (*)(const BMSANT::packet_raw_reverse_t *data);
	
	public:
		
		BMSAnt() : BMSDeviceInterface(), _callback_ready(nullptr), _busy(false), _ready(false), _alarm(false), _request_try_count(0), _last_request_time(0)
		{
			memset(_data, 0x00, sizeof(_data));
			
			return;
		}
		
		void SetReadyCallback(callback_ready_t ready)
		{
			_callback_ready = ready;
			
			return;
		}
		
		virtual void Init() override
		{

		}
		
		virtual void Tick(uint32_t &time) override
		{
			
			// Объект-хранилище данных бмс
			BMSData::BMSDataObj &bms_data = _manager->bms_data[_idx];
			
			if(_ready == true)
			{
				_ready = false;
				_Barrier();

				_PostProcessing();
				
				{
					bms_data.data.current_pwr = data->total_current;
					bms_data.data.percent = data->capacity_percent;
					bms_data.data.power_pwr = data->total_power;
					bms_data.data.voltage_pwr = data->total_voltage;
					bms_data.data.cell_vmin_volt = data->cell_vmin_volt;
					bms_data.data.cell_vmax_volt = data->cell_vmax_volt;
					bms_data.data.cell_delta_volt = data->cell_vmax_volt - data->cell_vmin_volt;
					bms_data.data.cell_vmin_num = data->cell_vmin_num;
					bms_data.data.cell_vmax_num = data->cell_vmax_num;
					memcpy(bms_data.data.cell_voltage, data->cell_voltage, sizeof(data->cell_voltage));

					_alarm = (data->status_charge_fet > 1 || data->status_dcharge_fet > 1);
					_error.code = (_alarm == true) ? ERROR_CTRL : ERROR_NONE;
					#warning Add return status_* code
					
					bms_data.data.stat_charge = data->status_charge_fet;
					bms_data.data.stat_discharge = data->status_dcharge_fet;
					
					if(_callback_ready != nullptr)
					{
						_callback_ready(data);
					}
				}

				_Barrier();
				_busy = false;
				_request_try_count = 0;
			}
			
			if(time - _last_request_time > BMSANT::PacketRequestInterval)
			{
				_last_request_time = time;

				_manager->DataTx(_idx, BMSANT::PacketRequest, sizeof(BMSANT::PacketRequest));

				if(_request_try_count <= REQUEST_TRY_MAX) _request_try_count++;
			}

			if(_request_try_count > REQUEST_TRY_MAX)
			{
				bms_data.Clear();
				_error.code = ERROR_LOST;
				_alarm = false;
			}
			
			return;
		}
		
		// Приём пакета, в прерывании. Минимум самый важный действий.
		virtual void DataRx(const uint8_t *raw, const uint8_t length) override
		{
			if(_busy == true){ _error.code = ERROR_BUSY; return; }
			if(length != BMSANT::PacketSize){ _error.code = ERROR_LENGTH; return; }
			if(memcmp(BMSANT::PacketHeader, raw, sizeof(BMSANT::PacketHeader)) != 0){ _error.code = ERROR_HEADER; return; }
			if(_CheckCRCSum(raw) == false){ _error.code = ERROR_CRC; return; }
			
			memcpy(_data, raw, sizeof(_data));
			_Barrier();
			
			// Пакет исправен: сбрасываем ошибку канала, но не теряем аварию контроллера
			_error.code = (_alarm == true) ? ERROR_CTRL : ERROR_NONE;
			_busy = true;
			_ready = true;

			return;
		}
		
		// Объект готовых данных.
		const BMSANT::packet_raw_reverse_t *data = (BMSANT::packet_raw_reverse_t *)_data;
		
	private:
		
		// Компиляторный барьер: запрещает переносить обращения к памяти (_data) через флаги.
		// На одноядерном Cortex-M3 этого достаточно, __DMB() не нужен.
		static inline void _Barrier()
		{
			__asm__ __volatile__("" ::: "memory");
		}

		bool _CheckCRCSum(const uint8_t *array)
		{
			uint16_t crc = 0x0000;
			
			for(uint8_t i = 4; i < 138; ++i) { crc += array[i]; }
			
			return ( ((crc >> 8) & 0xFF) == array[138] && (crc & 0xFF) == array[139] );
		}
		
		void _PostProcessing()
		{
			// Т.к. данные представлены в формате big-endian, обращаем массив для просторы работы
			array_reverse(_data, sizeof(_data));
			
			BMSANT::packet_raw_reverse_t *data = (BMSANT::packet_raw_reverse_t *) _data;
			array_reverse(data->cell_voltage, BMSANT::CellsNumber);
			array_reverse(data->temperature, BMSANT::TempsNumber);
			
			return;
		}
		
		callback_ready_t _callback_ready;
		
		volatile bool _busy;					// Флаг того, что разбор данных не окончен и новые копировать нельзя
		volatile bool _ready;					// Флаг того, что массив данные приняты и готовы к анализу
		volatile bool _alarm;					// Контроллер сообщает об аварии
		uint8_t _data[BMSANT::PacketSize];		// Холодный массив данных (Работа в программе)
		uint8_t _request_try_count;				// Кол-во попыток запроса данных

		uint32_t _last_request_time;
		
};
